"""Candle model and the shared OHLCV validation rules.

Providers only parse their own file/response format. Every raw row passes
through :func:`validate_rows`, so malformed records are reported once and are
never written into a dataset.
"""

from typing import NamedTuple, Sequence

MAX_REPORTED_ERRORS = 20


class Candle(NamedTuple):
    """One normalized one-minute candle."""

    timestamp_ms: int
    open: float
    high: float
    low: float
    close: float
    volume: float


def _parse_float(value) -> float:
    return float(value)


def validate_row(row: Sequence) -> tuple[Candle | None, str | None]:
    """Validate one raw row and return ``(candle, error)``.

    The checks are intentionally explicit: the project is a teaching project,
    so the reason a record was rejected must stay readable in the CLI output.
    """
    if len(row) != 6:
        return None, f"expected 6 fields, got {len(row)}"

    try:
        timestamp_ms = int(float(row[0]))
    except (TypeError, ValueError):
        return None, f"invalid timestamp {row[0]!r}"
    if timestamp_ms <= 0:
        return None, f"non-positive timestamp {timestamp_ms}"

    try:
        open_price = _parse_float(row[1])
        high = _parse_float(row[2])
        low = _parse_float(row[3])
        close = _parse_float(row[4])
        volume = _parse_float(row[5])
    except (TypeError, ValueError):
        return None, f"non-numeric OHLCV values {tuple(row)!r}"

    for name, value in (("open", open_price), ("high", high), ("low", low), ("close", close)):
        if value != value or value in (float("inf"), float("-inf")):  # NaN / infinity
            return None, f"{name} is not finite"
        if value <= 0.0:
            return None, f"{name} must be positive, got {value}"

    if volume != volume or volume in (float("inf"), float("-inf")):
        return None, "volume is not finite"
    if volume < 0.0:
        return None, f"volume must be non-negative, got {volume}"

    if high < open_price or high < close or high < low:
        return None, f"high {high} is below open/close/low"
    if low > open_price or low > close:
        return None, f"low {low} is above open/close"

    return Candle(timestamp_ms, open_price, high, low, close, volume), None


def validate_rows(rows: Sequence[Sequence]) -> tuple[list[Candle], int, int, list[str]]:
    """Validate a provider batch.

    Returns ``(candles, rejected, duplicates, errors)``. Within one batch the
    last occurrence of a timestamp wins, because providers occasionally publish
    a corrected version of the same minute.
    """
    by_timestamp: dict[int, Candle] = {}
    rejected = 0
    duplicates = 0
    errors: list[str] = []

    for index, row in enumerate(rows):
        candle, error = validate_row(row)
        if error is not None:
            rejected += 1
            if len(errors) < MAX_REPORTED_ERRORS:
                errors.append(f"row {index + 1}: {error}")
            continue
        if candle.timestamp_ms in by_timestamp:
            duplicates += 1
        by_timestamp[candle.timestamp_ms] = candle

    candles = sorted(by_timestamp.values(), key=lambda item: item.timestamp_ms)
    return candles, rejected, duplicates, errors
