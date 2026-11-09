"""Polygon.io one-minute aggregate ingestion.

The API key is read from an environment variable (default ``POLYGON_API_KEY``)
and is never written to config files or output. Pagination follows the
provider's ``next_url`` and requests are paced to the configured rate limit
(five calls per minute on the free Stocks Basic plan).
"""

import json
import os
import time
import urllib.error
import urllib.parse
import urllib.request

from providers import FetchResult, MissingCredentialsError, ProviderError
from utils import timeutil

USER_AGENT = "realTimeStockMarketOrderBookSimulator-ingestion/1.0"


def _http_get_json(url: str, timeout: int = 60) -> dict:
    request = urllib.request.Request(
        url, headers={"User-Agent": USER_AGENT, "Accept": "application/json"}
    )
    try:
        with urllib.request.urlopen(request, timeout=timeout) as response:
            return json.loads(response.read().decode("utf-8"))
    except urllib.error.HTTPError as error:
        body = error.read().decode("utf-8", errors="replace")[:300]
        if error.code in (401, 403):
            raise ProviderError(
                "Polygon rejected the request "
                f"(HTTP {error.code}); check POLYGON_API_KEY and plan access. {body}"
            ) from error
        raise ProviderError(f"Polygon request failed (HTTP {error.code}): {body}") from error
    except urllib.error.URLError as error:
        raise ProviderError(f"cannot reach Polygon: {error.reason}") from error
    except json.JSONDecodeError as error:
        raise ProviderError("Polygon returned invalid JSON") from error


def build_url(base_url: str, symbol: str, start_ms: int, end_ms: int, api_key: str) -> str:
    """First-page aggregates URL for the requested date range."""
    start_date = timeutil.ms_to_datetime(start_ms).date().isoformat()
    end_date = timeutil.ms_to_datetime(end_ms).date().isoformat()
    query = urllib.parse.urlencode(
        {
            "adjusted": "true",
            "sort": "asc",
            "limit": "50000",
            "apiKey": api_key,
        }
    )
    return (
        f"{base_url.rstrip('/')}/v2/aggs/ticker/{urllib.parse.quote(symbol)}"
        f"/range/1/minute/{start_date}/{end_date}?{query}"
    )


def _with_api_key(url: str, api_key: str) -> str:
    if "apiKey=" in url:
        return url
    separator = "&" if "?" in url else "?"
    return f"{url}{separator}apiKey={urllib.parse.quote(api_key)}"


def fetch(provider_cfg: dict, asset: dict, start_ms: int, end_ms: int, log=print) -> FetchResult:
    """Fetch every aggregate page for ``[start_ms, end_ms]``."""
    api_key_name = provider_cfg.get("apiKeyEnv", "POLYGON_API_KEY")
    api_key = os.environ.get(api_key_name, "").strip()
    if not api_key:
        raise MissingCredentialsError(f"{api_key_name} is not set")

    base_url = provider_cfg.get("baseUrl", "https://api.polygon.io")
    delay_seconds = float(provider_cfg.get("requestDelaySeconds", 0.0))
    if "requestDelaySeconds" not in provider_cfg:
        per_minute = int(provider_cfg.get("requestsPerMinute", 5))
        delay_seconds = 60.0 / per_minute if per_minute > 0 else 0.0

    next_url = build_url(base_url, asset["datasetSymbol"], start_ms, end_ms, api_key)
    rows: list[tuple] = []
    requests_made = 0

    while next_url:
        payload = _http_get_json(next_url)
        status = str(payload.get("status", "")).upper()
        if status in ("ERROR", "NOT_AUTHORIZED"):
            message = payload.get("error") or payload.get("message") or status
            raise ProviderError(f"Polygon error for {asset['datasetSymbol']}: {message}")

        for item in payload.get("results") or []:
            rows.append(
                (
                    item.get("t"),
                    item.get("o"),
                    item.get("h"),
                    item.get("l"),
                    item.get("c"),
                    item.get("v", 0),
                )
            )
        requests_made += 1

        next_url = payload.get("next_url")
        if next_url:
            next_url = _with_api_key(next_url, api_key)
            if delay_seconds > 0:
                time.sleep(delay_seconds)

    return FetchResult(rows, requests_made, 0)
