"""UTC date and timestamp helpers.

The normalized datasets are always UTC epoch milliseconds, so every helper in
this module works in UTC and never depends on the machine timezone.
"""

from datetime import date, datetime, timezone


def now_ms() -> int:
    """Current UTC time as epoch milliseconds."""
    return int(datetime.now(timezone.utc).timestamp() * 1000)


def ms_to_datetime(milliseconds: int) -> datetime:
    """Convert epoch milliseconds to a timezone-aware UTC datetime."""
    return datetime.fromtimestamp(milliseconds / 1000.0, tz=timezone.utc)


def format_ms(milliseconds: int) -> str:
    """Human-readable UTC label used in CLI output."""
    if not milliseconds:
        return "none"
    return ms_to_datetime(milliseconds).strftime("%Y-%m-%d %H:%M:%S UTC")


def one_year_cutoff_ms(now: datetime) -> int:
    """Return ``now`` minus one calendar year as epoch milliseconds.

    A calendar year is used rather than a fixed 365-day offset so leap years
    behave correctly. February 29 falls back to February 28 in non-leap years.
    """
    if now.tzinfo is None:
        raise ValueError("now must be timezone-aware")
    try:
        cutoff = now.replace(year=now.year - 1)
    except ValueError:
        cutoff = now.replace(year=now.year - 1, day=28)
    return int(cutoff.timestamp() * 1000)


def month_bounds(year: int, month: int) -> tuple[date, date]:
    """Return ``[first day of month, first day of next month)``."""
    start = date(year, month, 1)
    if month == 12:
        next_month = date(year + 1, 1, 1)
    else:
        next_month = date(year, month + 1, 1)
    return start, next_month
