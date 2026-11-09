"""Normalized CSV storage: read, validate, merge and write atomically.

The dataset format is fixed so Phase 3 can read it without provider-specific
knowledge:

    timestamp_ms,open,high,low,close,volume

One file per asset, ascending UTC timestamps, one-minute bars only.
"""

import csv
import hashlib
import os
import tempfile
from pathlib import Path
from typing import Iterable, Sequence

from utils.validation import Candle, validate_rows

HEADER = ["timestamp_ms", "open", "high", "low", "close", "volume"]


def _number(value: float) -> str:
    """Shortest round-trip representation, preserving provider precision."""
    return repr(float(value))


def sha256_file(path: Path) -> str:
    """SHA-256 of a file, read in chunks so large datasets stay cheap."""
    digest = hashlib.sha256()
    with Path(path).open("rb") as handle:
        for block in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def read_candles(path: Path) -> tuple[list[Candle], int, int, list[str]]:
    """Read and validate an existing dataset.

    Returns ``(candles, rejected, duplicates, errors)``. A missing or empty
    file returns an empty list. A wrong header raises ``ValueError`` instead of
    guessing, so an incompatible file is never silently overwritten.
    """
    path = Path(path)
    if not path.exists():
        return [], 0, 0, []

    raw_rows: list[list[str]] = []
    with path.open("r", encoding="utf-8", newline="") as handle:
        reader = csv.reader(handle)
        header = next(reader, None)
        if header is None:
            return [], 0, 0, []
        if [column.strip() for column in header] != HEADER:
            raise ValueError(
                f"unexpected CSV header in {path}: expected {','.join(HEADER)}, got {','.join(header)}"
            )
        for row in reader:
            if not row or all(not field.strip() for field in row):
                continue
            raw_rows.append(row)

    return validate_rows(raw_rows)


def write_candles_atomic(path: Path, candles: Sequence[Candle]) -> str:
    """Write a dataset through a temporary file and return its SHA-256.

    ``os.replace`` is atomic on the same filesystem, so a crash cannot leave a
    half-written CSV in place of a valid one.
    """
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    descriptor, temporary_name = tempfile.mkstemp(
        prefix=path.name + ".", suffix=".tmp", dir=str(path.parent)
    )
    try:
        with os.fdopen(descriptor, "w", encoding="utf-8", newline="") as handle:
            writer = csv.writer(handle)
            writer.writerow(HEADER)
            for candle in candles:
                writer.writerow(
                    [
                        candle.timestamp_ms,
                        _number(candle.open),
                        _number(candle.high),
                        _number(candle.low),
                        _number(candle.close),
                        _number(candle.volume),
                    ]
                )
            handle.flush()
            os.fsync(handle.fileno())
        os.replace(temporary_name, path)
    except BaseException:
        # Never leave a temporary file behind after a failed write.
        if os.path.exists(temporary_name):
            os.unlink(temporary_name)
        raise
    return sha256_file(path)


def merge_candles(
    existing: Iterable[Candle], incoming: Iterable[Candle], cutoff_ms: int
) -> tuple[list[Candle], int]:
    """Merge two candle lists, dropping old timestamps and duplicates.

    The incoming provider record wins when a timestamp appears in both lists:
    recent candles can be corrected by the provider, and the newest validated
    value is the one we want to keep. The returned duplicate count covers both
    overlap with the existing dataset and duplicates inside the new batch.
    """
    by_timestamp: dict[int, Candle] = {}
    total = 0
    for candle in existing:
        by_timestamp[candle.timestamp_ms] = candle
        total += 1
    for candle in incoming:
        by_timestamp[candle.timestamp_ms] = candle
        total += 1

    duplicates = total - len(by_timestamp)
    merged = [
        candle
        for candle in by_timestamp.values()
        if candle.timestamp_ms >= cutoff_ms
    ]
    merged.sort(key=lambda item: item.timestamp_ms)
    return merged, duplicates
