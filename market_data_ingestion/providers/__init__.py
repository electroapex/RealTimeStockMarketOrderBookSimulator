"""Official historical-data providers.

Every provider returns raw six-field rows (timestamp_ms, open, high, low,
close, volume) so the shared validator in ``utils.validation`` is the single
place that decides whether a candle is usable.
"""

from typing import NamedTuple


class ProviderError(Exception):
    """A provider request or archive failed in a way the user must see."""


class MissingCredentialsError(ProviderError):
    """The provider needs an environment variable that is not set."""


class FetchResult(NamedTuple):
    """What one provider call produced.

    ``rows`` are raw six-field tuples (not yet validated). ``downloads`` counts
    completed archive/page fetches and ``skipped`` counts unavailable archives
    that were tolerated (for example a holiday with no daily file).
    """

    rows: list
    downloads: int = 0
    skipped: int = 0
