#!/usr/bin/env python3
"""Download, validate and store historical one-minute OHLCV datasets.

Phase 2 scope: this utility only prepares local CSV files and a manifest for a
later replay engine. It is independent of the C++ backend at runtime and makes
no attempt to simulate or invent market data.

Usage:
    python3 market_data_ingestion/fetch_historical_data.py --all
    python3 market_data_ingestion/fetch_historical_data.py --symbol BTCUSDT
    python3 market_data_ingestion/fetch_historical_data.py --status
"""

import argparse
import json
import sys
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

from providers import FetchResult, MissingCredentialsError, ProviderError, binance, polygon
from utils import json_store, manifest as manifest_utils, timeutil
from utils.validation import validate_rows

FETCHERS = {
    "binance-vision": binance.fetch,
    "polygon": polygon.fetch,
}
MANIFEST_NAME = "manifest.json"


def load_config(path: Path) -> dict:
    """Load and validate ``config.json``, resolving the output directory."""
    path = Path(path)
    try:
        with path.open("r", encoding="utf-8") as handle:
            config = json.load(handle)
    except OSError as error:
        raise ValueError(f"cannot read config {path}: {error}") from error
    except json.JSONDecodeError as error:
        raise ValueError(f"invalid JSON in {path}: {error}") from error

    for key in ("interval", "maxHistoryMonths", "overlapMinutes", "outputDir", "providers", "assets"):
        if key not in config:
            raise ValueError(f"config is missing '{key}'")
    if config["interval"] != "1m":
        raise ValueError("only the 1m interval is supported")
    if not (1 <= int(config["maxHistoryMonths"]) <= 12):
        raise ValueError("maxHistoryMonths must be between 1 and 12")
    if int(config["overlapMinutes"]) < 0:
        raise ValueError("overlapMinutes must be zero or positive")

    output_dir = Path(config["outputDir"])
    if not output_dir.is_absolute():
        output_dir = (REPO_ROOT / output_dir).resolve()
    config["outputDir"] = str(output_dir)

    providers = config["providers"]
    if not isinstance(providers, dict) or not providers:
        raise ValueError("config.providers must be a non-empty object")
    assets = config["assets"]
    if not isinstance(assets, dict) or not assets:
        raise ValueError("config.assets must be a non-empty object")

    for symbol, asset in assets.items():
        provider = asset.get("provider")
        if provider not in providers:
            raise ValueError(f"asset {symbol} uses unknown provider '{provider}'")
        if provider not in FETCHERS:
            raise ValueError(f"asset {symbol} uses unsupported provider '{provider}'")
        for key in ("datasetSymbol", "instrumentSymbol", "quoteAsset", "license"):
            if not asset.get(key):
                raise ValueError(f"asset {symbol} is missing '{key}'")
    return config


def select_assets(config: dict, symbols: list[str] | None) -> list[tuple[str, dict]]:
    """Return the requested assets, or every enabled asset by default."""
    assets = config["assets"]
    if symbols:
        unknown = [symbol for symbol in symbols if symbol not in assets]
        if unknown:
            raise ValueError("unknown asset(s): " + ", ".join(unknown) + "; known: " + ", ".join(assets))
        return [(symbol, assets[symbol]) for symbol in symbols]

    selected = [(symbol, asset) for symbol, asset in assets.items() if asset.get("enabled", False)]
    if not selected:
        raise ValueError("no assets are enabled in config.json")
    return selected


def _new_or_updated(existing: list, merged: list) -> int:
    """Count rows whose value differs from what was already stored."""
    existing_by_timestamp = {candle.timestamp_ms: candle for candle in existing}
    return sum(1 for candle in merged if existing_by_timestamp.get(candle.timestamp_ms) != candle)


def run_ingestion(
    config: dict,
    selected: list[tuple[str, dict]],
    now_ms: int | None = None,
    fetchers: dict | None = None,
    log=print,
) -> dict:
    """Fetch, validate, merge and persist each selected asset.

    A failure for one asset leaves every other asset untouched. Nothing is
    written until the full merge for that asset has succeeded.
    """
    fetchers = fetchers or FETCHERS
    now_ms = now_ms if now_ms is not None else timeutil.now_ms()
    output_dir = Path(config["outputDir"])
    output_dir.mkdir(parents=True, exist_ok=True)
    manifest_path = output_dir / MANIFEST_NAME

    try:
        manifest = manifest_utils.load_manifest(manifest_path)
    except ValueError as error:
        log(f"FATAL: {error}")
        return {"succeeded": 0, "skipped": 0, "failed": len(selected)}

    cutoff_ms = timeutil.months_cutoff_ms(timeutil.ms_to_datetime(now_ms), int(config["maxHistoryMonths"]))
    overlap_ms = int(config["overlapMinutes"]) * 60_000
    summary = {"succeeded": 0, "skipped": 0, "failed": 0}

    for symbol, asset in selected:
        log(f"[{symbol}] {asset['provider']}")
        json_path = output_dir / f"{symbol}_1m.json"

        try:
            if json_path.exists():
                existing, rejected_existing, _, _ = json_store.read_candles(json_path)
            else:
                existing, rejected_existing = [], 0
        except ValueError as error:
            log(f"  result          : FAILED - existing JSON is invalid: {error}")
            summary["failed"] += 1
            continue
        if rejected_existing:
            log(f"  warning         : {rejected_existing} invalid row(s) in the existing JSON were ignored")

        latest_ms = existing[-1].timestamp_ms if existing else 0
        start_ms = cutoff_ms if not existing else max(cutoff_ms, latest_ms - overlap_ms)
        if start_ms > now_ms:
            start_ms = now_ms

        log(f"  existing latest : {timeutil.format_ms(latest_ms)}")
        log(f"  fetch range     : {timeutil.format_ms(start_ms)} -> {timeutil.format_ms(now_ms)}")

        provider_cfg = dict(config["providers"][asset["provider"]])
        provider_cfg["interval"] = config["interval"]
        provider_cfg["cacheDir"] = str(output_dir / ".cache" / asset["provider"])
        fetcher = fetchers.get(asset["provider"])
        if fetcher is None:
            log(f"  result          : FAILED - no fetcher for provider '{asset['provider']}'")
            summary["failed"] += 1
            continue

        try:
            result = fetcher(provider_cfg, asset, start_ms, now_ms, log=log)
        except MissingCredentialsError as error:
            log(f"  result          : SKIPPED - {error}; existing dataset preserved")
            summary["skipped"] += 1
            continue
        except (ProviderError, OSError, ValueError) as error:
            log(f"  result          : FAILED - {error}; existing dataset preserved")
            summary["failed"] += 1
            continue

        validated, rejected, batch_duplicates, errors = validate_rows(result.rows)
        merged, duplicates = json_store.merge_candles(existing, validated, cutoff_ms)
        duplicates += batch_duplicates
        added = _new_or_updated(existing, merged)
        changed = len(merged) != len(existing) or added > 0

        log(f"  downloads       : {result.downloads} succeeded, {result.skipped} skipped")
        log(
            f"  records         : {len(result.rows)} received, {len(validated)} valid, "
            f"{rejected} rejected, {duplicates} duplicate(s) removed"
        )
        for message in errors:
            log(f"    rejected {message}")

        if not merged:
            if changed:
                json_store.write_candles_atomic(json_path, [], symbol=asset["instrumentSymbol"], timeframe=config["interval"])
                manifest["symbols"].pop(symbol, None)
                manifest["generatedAtMs"] = now_ms
                manifest_utils.save_manifest_atomic(manifest_path, manifest)
            log("  result          : OK - no candles inside the one-year window")
            summary["succeeded"] += 1
            continue

        if changed:
            json_store.write_candles_atomic(json_path, merged, symbol=asset["instrumentSymbol"], timeframe=config["interval"])
        manifest["symbols"][symbol] = manifest_utils.build_entry(
            asset, asset["provider"], merged, json_path, now_ms, config["interval"]
        )
        manifest["generatedAtMs"] = now_ms
        manifest_utils.save_manifest_atomic(manifest_path, manifest)

        log(f"  saved           : {added} new/updated, {len(merged)} total rows")
        log(
            "  coverage        : "
            f"{timeutil.format_ms(merged[0].timestamp_ms)} -> {timeutil.format_ms(merged[-1].timestamp_ms)}"
        )
        log("  result          : OK")
        summary["succeeded"] += 1

    return summary


def status_report(config: dict, selected: list[tuple[str, dict]], log=print) -> int:
    """Print local coverage and manifest consistency without any network call."""
    output_dir = Path(config["outputDir"])
    manifest_path = output_dir / MANIFEST_NAME
    try:
        manifest = manifest_utils.load_manifest(manifest_path)
    except ValueError as error:
        log(f"manifest error: {error}")
        manifest = {"symbols": {}}

    log(f"Dataset directory: {output_dir}")
    log(f"Manifest: {manifest_path if manifest_path.exists() else 'not created yet'}")
    failures = 0

    for symbol, asset in selected:
        json_path = output_dir / f"{symbol}_1m.json"
        entry = manifest.get("symbols", {}).get(symbol)
        state = "enabled" if asset.get("enabled") else "disabled"
        log(f"[{symbol}] {asset['provider']} ({state})")
        if not json_path.exists():
            log("  file            : missing")
            continue

        try:
            candles, rejected, duplicates, _ = json_store.read_candles(json_path)
        except ValueError as error:
            log(f"  file            : INVALID - {error}")
            failures += 1
            continue

        log(f"  rows            : {len(candles)}")
        if candles:
            log(
                "  coverage        : "
                f"{timeutil.format_ms(candles[0].timestamp_ms)} -> {timeutil.format_ms(candles[-1].timestamp_ms)}"
            )
        log(f"  rejected        : {rejected}, duplicates: {duplicates}")

        actual_sha = json_store.sha256_file(json_path)
        if entry:
            log(
                f"  manifest        : {entry.get('rows')} rows, sha {str(entry.get('sha256', ''))[:12]}, "
                f"updated {timeutil.format_ms(entry.get('updatedAtMs', 0))}"
            )
            if entry.get("rows") != len(candles) or entry.get("sha256") != actual_sha:
                log("  warning         : manifest does not match the CSV (rerun to refresh)")
        else:
            log("  manifest        : no entry")

    return 0 if failures == 0 else 1


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Download and store official one-minute historical OHLCV datasets."
    )
    parser.add_argument(
        "--symbol",
        action="append",
        metavar="SYMBOL",
        help="asset to fetch (repeatable, e.g. --symbol BTCUSDT --symbol AAPL)",
    )
    parser.add_argument("--all", action="store_true", help="fetch every enabled asset")
    parser.add_argument("--status", action="store_true", help="show local coverage and exit")
    parser.add_argument(
        "--config",
        default=str(SCRIPT_DIR / "config.json"),
        help="path to config.json (default: market_data_ingestion/config.json)",
    )
    args = parser.parse_args(argv)

    if args.symbol and args.all:
        parser.error("use either --symbol or --all, not both")

    try:
        config = load_config(Path(args.config))
        selected = select_assets(config, args.symbol)
    except ValueError as error:
        print(f"error: {error}")
        return 2

    if args.status:
        return status_report(config, selected)

    summary = run_ingestion(config, selected)
    print()
    print(
        f"Summary: {summary['succeeded']} succeeded, {summary['skipped']} skipped, "
        f"{summary['failed']} failed"
    )
    return 0 if summary["failed"] == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
