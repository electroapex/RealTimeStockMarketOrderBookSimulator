"""End-to-end ingestion tests using an injected fake provider (no network)."""

import json
import sys
import tempfile
import unittest
from datetime import datetime, timedelta, timezone
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import fetch_historical_data as ingest
from providers import FetchResult, MissingCredentialsError, ProviderError
from utils import json_store, manifest as manifest_utils
from utils.validation import Candle

NOW = int(datetime(2026, 11, 9, 12, 0, tzinfo=timezone.utc).timestamp() * 1000)
HOUR = 60 * 60 * 1000
MINUTE = 60 * 1000
DAY = 24 * HOUR


def row(timestamp_ms, price=100.0):
    return (timestamp_ms, price, price + 1.0, price - 1.0, price + 0.5, 10.0)


def asset(symbol="AAA", enabled=True):
    return {
        "provider": "fake",
        "datasetSymbol": symbol,
        "instrumentSymbol": symbol,
        "quoteAsset": "USD",
        "license": "test-license",
        "enabled": enabled,
    }


def config_for(directory, assets):
    return {
        "interval": "1m",
        "maxHistoryMonths": 12,
        "overlapMinutes": 5,
        "outputDir": str(directory),
        "providers": {"fake": {}},
        "assets": assets,
    }


class FakeFetcher:
    """Return queued rows per symbol; an Exception value is raised instead."""

    def __init__(self, responses):
        self.responses = {
            symbol: list(items) if isinstance(items, list) else [items]
            for symbol, items in responses.items()
        }
        self.calls = []

    def __call__(self, provider_cfg, asset_config, start_ms, end_ms, log=print):
        symbol = asset_config["datasetSymbol"]
        self.calls.append((symbol, start_ms, end_ms))
        item = self.responses[symbol].pop(0)
        if isinstance(item, Exception):
            raise item
        return FetchResult(item, 1, 0)


class IngestionTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)

    def test_second_run_is_incremental_and_deduplicates(self):
        fetcher = FakeFetcher(
            {
                "AAA": [
                    [row(NOW - 2 * HOUR), row(NOW - HOUR)],
                    [row(NOW - 2 * HOUR, 200.0), row(NOW - 3 * HOUR)],
                ]
            }
        )
        config = config_for(self.root, {"AAA": asset()})

        first = ingest.run_ingestion(config, [("AAA", asset())], now_ms=NOW, fetchers={"fake": fetcher})
        self.assertEqual(first["succeeded"], 1)

        second = ingest.run_ingestion(config, [("AAA", asset())], now_ms=NOW, fetchers={"fake": fetcher})
        self.assertEqual(second["succeeded"], 1)

        candles, _, duplicates, _ = json_store.read_candles(self.root / "AAA_1m.json")
        self.assertEqual(len(candles), 3)
        self.assertEqual(duplicates, 0)
        self.assertEqual(len({candle.timestamp_ms for candle in candles}), 3)
        by_timestamp = {candle.timestamp_ms: candle for candle in candles}
        self.assertEqual(by_timestamp[NOW - 2 * HOUR].open, 200.0)
        # The second request starts at the latest stored minute minus the overlap.
        self.assertEqual(fetcher.calls[1][1], NOW - HOUR - 5 * MINUTE)

        manifest = manifest_utils.load_manifest(self.root / "manifest.json")
        self.assertEqual(manifest["symbols"]["AAA"]["rows"], 3)
        self.assertEqual(manifest["symbols"]["AAA"]["toMs"], NOW - HOUR)

    def test_rows_outside_one_year_are_dropped(self):
        fetcher = FakeFetcher({"AAA": [[row(NOW - 400 * DAY), row(NOW - HOUR)]]})
        config = config_for(self.root, {"AAA": asset()})

        summary = ingest.run_ingestion(config, [("AAA", asset())], now_ms=NOW, fetchers={"fake": fetcher})
        self.assertEqual(summary["succeeded"], 1)

        candles, _, _, _ = json_store.read_candles(self.root / "AAA_1m.json")
        self.assertEqual(len(candles), 1)
        self.assertEqual(candles[0].timestamp_ms, NOW - HOUR)

    def test_failure_for_one_asset_preserves_the_other_dataset(self):
        b_path = self.root / "BBB_1m.json"
        b_candles = [Candle(NOW - MINUTE, 10.0, 11.0, 9.0, 10.5, 1.0)]
        json_store.write_candles_atomic(b_path, b_candles)
        manifest = {
            "version": 1,
            "generatedAtMs": 1,
            "symbols": {"BBB": {"rows": 1, "sha256": json_store.sha256_file(b_path)}},
        }
        manifest_utils.save_manifest_atomic(self.root / "manifest.json", manifest)

        fetcher = FakeFetcher({"AAA": [[row(NOW - HOUR)]], "BBB": ProviderError("provider down")})
        config = config_for(self.root, {"AAA": asset("AAA"), "BBB": asset("BBB")})

        summary = ingest.run_ingestion(
            config,
            [("AAA", asset("AAA")), ("BBB", asset("BBB"))],
            now_ms=NOW,
            fetchers={"fake": fetcher},
        )

        self.assertEqual(summary["succeeded"], 1)
        self.assertEqual(summary["failed"], 1)
        self.assertTrue((self.root / "AAA_1m.json").exists())
        self.assertEqual(json_store.read_candles(b_path)[0], b_candles)
        self.assertEqual(
            manifest_utils.load_manifest(self.root / "manifest.json")["symbols"]["BBB"],
            {"rows": 1, "sha256": json_store.sha256_file(b_path)},
        )

    def test_missing_credentials_skips_and_preserves_existing_data(self):
        b_path = self.root / "BBB_1m.json"
        b_candles = [Candle(NOW - MINUTE, 10.0, 11.0, 9.0, 10.5, 1.0)]
        json_store.write_candles_atomic(b_path, b_candles)
        before = b_path.read_bytes()

        fetcher = FakeFetcher({"BBB": [MissingCredentialsError("POLYGON_API_KEY is not set")]})
        config = config_for(self.root, {"BBB": asset("BBB")})

        summary = ingest.run_ingestion(
            config, [("BBB", asset("BBB"))], now_ms=NOW, fetchers={"fake": fetcher}
        )

        self.assertEqual(summary["skipped"], 1)
        self.assertEqual(summary["failed"], 0)
        self.assertEqual(b_path.read_bytes(), before)

    def test_empty_result_does_not_create_a_dataset(self):
        fetcher = FakeFetcher({"AAA": [[]]})
        config = config_for(self.root, {"AAA": asset()})

        summary = ingest.run_ingestion(config, [("AAA", asset())], now_ms=NOW, fetchers={"fake": fetcher})
        self.assertEqual(summary["succeeded"], 1)
        self.assertFalse((self.root / "AAA_1m.json").exists())

    def test_status_report_reads_manifest_and_csv(self):
        fetcher = FakeFetcher({"AAA": [[row(NOW - HOUR)]]})
        config = config_for(self.root, {"AAA": asset()})
        ingest.run_ingestion(config, [("AAA", asset())], now_ms=NOW, fetchers={"fake": fetcher})

        self.assertEqual(ingest.status_report(config, [("AAA", asset())], log=lambda message: None), 0)

    def test_load_config_rejects_more_than_twelve_months(self):
        raw = {
            "interval": "1m",
            "maxHistoryMonths": 13,
            "overlapMinutes": 5,
            "outputDir": str(self.root),
            "providers": {"polygon": {}},
            "assets": {"AAPL": asset("AAPL")},
        }
        path = self.root / "config.json"
        path.write_text(json.dumps(raw), encoding="utf-8")
        with self.assertRaises(ValueError):
            ingest.load_config(path)


if __name__ == "__main__":
    unittest.main()
