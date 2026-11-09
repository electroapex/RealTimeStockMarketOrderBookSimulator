"""Binance Vision historical kline ingestion.

Only the official public dataset bucket is used:

    https://data.binance.vision/data/spot/{monthly,daily}/klines/...

Monthly archives cover completed months. Daily archives cover the boundary
month (when the one-year cutoff starts mid-month) and the current incomplete
month. Every archive is checked against the published ``.CHECKSUM`` before it
is parsed or cached.
"""

import csv
import hashlib
import io
import os
import urllib.error
import urllib.request
import zipfile
from datetime import timedelta
from pathlib import Path

from providers import FetchResult, ProviderError
from utils import timeutil
from utils.json_store import sha256_file

USER_AGENT = "realTimeStockMarketOrderBookSimulator-ingestion/1.0"


def monthly_archive_url(base_url: str, market: str, symbol: str, interval: str, year: int, month: int) -> str:
    """Official monthly archive URL for one symbol/interval."""
    return (
        f"{base_url.rstrip('/')}/data/{market}/monthly/klines/{symbol}/{interval}/"
        f"{symbol}-{interval}-{year:04d}-{month:02d}.zip"
    )


def daily_archive_url(base_url: str, market: str, symbol: str, interval: str, day) -> str:
    """Official daily archive URL for one symbol/interval."""
    return (
        f"{base_url.rstrip('/')}/data/{market}/daily/klines/{symbol}/{interval}/"
        f"{symbol}-{interval}-{day.isoformat()}.zip"
    )


def _http_get(url: str, timeout: int = 60) -> bytes:
    request = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(request, timeout=timeout) as response:
        return response.read()


def fetch_checksum(url: str) -> str | None:
    """Return the published SHA-256, or ``None`` when the archive is absent."""
    try:
        text = _http_get(url + ".CHECKSUM").decode("utf-8")
    except urllib.error.HTTPError as error:
        if error.code == 404:
            return None
        raise ProviderError(f"cannot fetch checksum {url}.CHECKSUM: HTTP {error.code}") from error
    except urllib.error.URLError as error:
        raise ProviderError(f"cannot reach {url}: {error.reason}") from error

    fields = text.split()
    if not fields:
        raise ProviderError(f"empty checksum file for {url}")
    digest = fields[0].strip().lower()
    if len(digest) != 64 or any(character not in "0123456789abcdef" for character in digest):
        raise ProviderError(f"malformed checksum for {url}")
    return digest


def download_archive(url: str, cache_dir: Path, expected_sha: str) -> Path | None:
    """Download and verify one archive, reusing a verified cached copy."""
    cache_dir = Path(cache_dir)
    cache_dir.mkdir(parents=True, exist_ok=True)
    cache_path = cache_dir / url.rsplit("/", 1)[-1]

    if cache_path.exists() and sha256_file(cache_path) == expected_sha:
        return cache_path

    try:
        payload = _http_get(url)
    except urllib.error.HTTPError as error:
        if error.code == 404:
            return None
        raise ProviderError(f"cannot download {url}: HTTP {error.code}") from error
    except urllib.error.URLError as error:
        raise ProviderError(f"cannot reach {url}: {error.reason}") from error

    actual_sha = hashlib.sha256(payload).hexdigest()
    if actual_sha != expected_sha:
        raise ProviderError(
            f"checksum mismatch for {cache_path.name}: expected {expected_sha}, got {actual_sha}"
        )

    temporary_path = cache_path.with_suffix(cache_path.suffix + ".part")
    try:
        temporary_path.write_bytes(payload)
        os.replace(temporary_path, cache_path)
    except BaseException:
        if temporary_path.exists():
            temporary_path.unlink()
        raise
    return cache_path


def parse_timestamp(value) -> int:
    """Normalize a Binance timestamp to epoch milliseconds.

    Binance has published second, millisecond and microsecond epoch values over
    time, so the magnitude decides the unit instead of a hardcoded assumption.
    """
    number = int(value)
    if number >= 10**14:  # microseconds
        return number // 1000
    if number >= 10**11:  # milliseconds
        return number
    return number * 1000  # seconds


def _timestamp_or_raw(value):
    try:
        return parse_timestamp(value)
    except (TypeError, ValueError):
        return value


def _looks_numeric(value) -> bool:
    return value.strip().lstrip("-").isdigit()


def extract_rows(zip_path: Path) -> list[tuple]:
    """Extract the first CSV member and keep only the normalized columns."""
    try:
        with zipfile.ZipFile(zip_path) as archive:
            member = next(
                (name for name in archive.namelist() if name.lower().endswith(".csv")),
                None,
            )
            if member is None:
                raise ProviderError(f"no CSV member inside {zip_path}")

            rows: list[tuple] = []
            with archive.open(member) as compressed:
                text = io.TextIOWrapper(compressed, encoding="utf-8", newline="")
                for index, fields in enumerate(csv.reader(text)):
                    if not fields:
                        continue
                    if index == 0 and not _looks_numeric(fields[0]):
                        continue  # header row
                    if len(fields) >= 6:
                        rows.append(
                            (
                                _timestamp_or_raw(fields[0]),
                                fields[1],
                                fields[2],
                                fields[3],
                                fields[4],
                                fields[5],
                            )
                        )
                    else:
                        rows.append(tuple(fields))
            return rows
    except zipfile.BadZipFile as error:
        raise ProviderError(f"invalid ZIP archive: {zip_path}") from error


def _archive_urls(base_url: str, market: str, symbol: str, interval: str, first_day, today) -> list[str]:
    """Choose monthly archives for completed months and daily files elsewhere."""
    last_complete_day = today - timedelta(days=1)
    if last_complete_day < first_day:
        return []

    urls: list[str] = []
    year, month = first_day.year, first_day.month
    while True:
        month_start, next_month = timeutil.month_bounds(year, month)
        if month_start > last_complete_day:
            break

        if next_month <= today:
            # Completed month: use the monthly archive when it lies fully inside
            # the one-year window; otherwise use daily files for the boundary.
            if month_start >= first_day:
                urls.append(monthly_archive_url(base_url, market, symbol, interval, year, month))
            else:
                day = first_day
                while day < next_month:
                    urls.append(daily_archive_url(base_url, market, symbol, interval, day))
                    day += timedelta(days=1)
        else:
            # Current incomplete month: daily archives up to yesterday.
            day = max(month_start, first_day)
            while day <= last_complete_day:
                urls.append(daily_archive_url(base_url, market, symbol, interval, day))
                day += timedelta(days=1)

        year, month = (year + 1, 1) if month == 12 else (year, month + 1)

    return urls


def fetch(provider_cfg: dict, asset: dict, start_ms: int, end_ms: int, log=print) -> FetchResult:
    """Fetch Binance archives covering ``[start_ms, end_ms]``."""
    symbol = asset["datasetSymbol"]
    interval = provider_cfg.get("interval", "1m")
    base_url = provider_cfg.get("baseUrl", "https://data.binance.vision")
    market = provider_cfg.get("market", "spot")
    cache_dir = Path(provider_cfg.get("cacheDir", ".binance-cache"))
    keep_archives = bool(provider_cfg.get("keepArchives", True))

    first_day = timeutil.ms_to_datetime(start_ms).date()
    today = timeutil.ms_to_datetime(end_ms).date()
    urls = _archive_urls(base_url, market, symbol, interval, first_day, today)

    rows: list[tuple] = []
    downloads = 0
    skipped = 0

    for url in urls:
        expected_sha = fetch_checksum(url)
        if expected_sha is None:
            skipped += 1
            log(f"    skipped missing archive: {url.rsplit('/', 1)[-1]}")
            continue

        archive = download_archive(url, cache_dir, expected_sha)
        if archive is None:
            skipped += 1
            log(f"    skipped missing archive: {url.rsplit('/', 1)[-1]}")
            continue

        rows.extend(extract_rows(archive))
        downloads += 1
        if not keep_archives:
            archive.unlink(missing_ok=True)

    return FetchResult(rows, downloads, skipped)
