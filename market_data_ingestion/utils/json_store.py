"""Normalized JSON storage: read, validate, merge and write atomically.

The dataset format is fixed so the C++ backend can read it without
provider-specific knowledge:

    {
      "symbol": "BTC",
      "timeframe": "1m",
      "metadata": {"source": "...", "interval": "1 minute"},
      "data": [
        {"timestamp": 28401120, "open": 100.0, "high": 102.0,
         "low": 99.0, "close": 101.0, "volume": 10.0}, ...
      ]
    }

``timestamp`` is stored in whole minutes (UTC epoch minutes). One file per
asset, ascending UTC timestamps, one-minute bars only.
"""

import hashlib
import json
import os
import tempfile
from pathlib import Path
from typing import Iterable, Sequence

from utils.validation import Candle, validate_rows

HEADER_FIELDS = ["timestamp", "open", "high", "low", "close", "volume"]


def _number(value: float):
    """Keep JSON numbers compact while preserving provider precision."""
    return float(value)


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with Path(path).open("rb") as handle:
        for block in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def _minutes_to_ms(value: int) -> int:
    return int(value) * 60_000


def _ms_to_minutes(value: int) -> int:
    return int(value) // 60_000


def read_candles(path: Path) -> tuple[list[Candle], int, int, list[str]]:
    """Read and validate an existing dataset.

    Returns ``(candles, rejected, duplicates, errors)``. A missing file
    returns an empty list. A wrong structure raises ``ValueError``.
    """
    path = Path(path)
    if not path.exists():
        return [], 0, 0, []

    try:
        with path.open("r", encoding="utf-8") as handle:
            payload = json.load(handle)
    except json.JSONDecodeError as error:
        raise ValueError(f"invalid JSON in {path}: {error}") from error

    if not isinstance(payload, dict):
        raise ValueError(f"invalid JSON structure in {path}: expected object")
    if "data" not in payload or not isinstance(payload["data"], list):
        raise ValueError(f"invalid JSON structure in {path}: missing data array")

    raw_rows: list[list] = []
    for entry in payload["data"]:
        if not isinstance(entry, dict):
            raise ValueError(f"invalid row in {path}: expected object")
        try:
            raw_rows.append(
                [
                    entry["timestamp"],
                    entry["open"],
                    entry["high"],
                    entry["low"],
                    entry["close"],
                    entry["volume"],
                ]
            )
        except KeyError as error:
            raise ValueError(f"invalid row in {path}: missing {error}") from error

    candles, rejected, duplicates, errors = validate_rows(raw_rows)
    # validate_rows expects timestamp in ms? It stores whatever int. We passed minutes.
    # Convert minutes -> ms for Candle.timestamp_ms.
    converted: list[Candle] = []
    for candle in candles:
        converted.append(
            Candle(
                timestamp_ms=_minutes_to_ms(candle.timestamp_ms),
                open=candle.open,
                high=candle.high,
                low=candle.low,
                close=candle.close,
                volume=candle.volume,
            )
        )
    return converted, rejected, duplicates, errors


def write_candles_atomic(path: Path, candles: Sequence[Candle], symbol: str = "", timeframe: str = "1m",
                         metadata: dict | None = None) -> str:
    """Write a dataset through a temporary file and return its SHA-256."""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    payload = {
        "symbol": symbol or path.stem.split("_")[0],
        "timeframe": timeframe,
        "metadata": metadata or {"source": "market_data_ingestion", "interval": "1 minute"},
        "data": [
            {
                "timestamp": _ms_to_minutes(candle.timestamp_ms),
                "open": _number(candle.open),
                "high": _number(candle.high),
                "low": _number(candle.low),
                "close": _number(candle.close),
                "volume": _number(candle.volume),
            }
            for candle in candles
        ],
    }
    descriptor, temporary_name = tempfile.mkstemp(
        prefix=path.name + ".", suffix=".tmp", dir=str(path.parent)
    )
    try:
        with os.fdopen(descriptor, "w", encoding="utf-8") as handle:
            json.dump(payload, handle, indent=2)
            handle.write("\n")
            handle.flush()
            os.fsync(handle.fileno())
        os.replace(temporary_name, path)
    except BaseException:
        if os.path.exists(temporary_name):
            os.unlink(temporary_name)
        raise
    return sha256_file(path)


def merge_candles(existing, incoming, cutoff_ms):
    by_timestamp: dict[int, Candle] = {}
    total = 0
    for candle in existing:
        by_timestamp[candle.timestamp_ms] = candle
        total += 1
    for candle in incoming:
        by_timestamp[candle.timestamp_ms] = candle
        total += 1
    duplicates = total - len(by_timestamp)
    merged = [c for c in by_timestamp.values() if c.timestamp_ms >= cutoff_ms]
    merged.sort(key=lambda item: item.timestamp_ms)
    return merged, duplicates
