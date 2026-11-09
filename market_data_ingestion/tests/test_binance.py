"""Local-fixture tests for the Binance Vision provider (no network access)."""

import hashlib
import io
import sys
import tempfile
import unittest
import urllib.error
import zipfile
from datetime import date, datetime, timezone
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from providers import ProviderError, binance

HEADER = (
    "open_time,open,high,low,close,volume,close_time,quote_volume,count,"
    "taker_buy_volume,taker_buy_quote_volume,ignore"
)


def archive_bytes(rows):
    """Build a Binance-shaped ZIP with a header and 12 columns per row."""
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w", zipfile.ZIP_DEFLATED) as archive:
        lines = [HEADER]
        for row in rows:
            extended = list(row) + [int(row[0]) + 60000, "0", "0", "0", "0", "0"]
            lines.append(",".join(str(value) for value in extended))
        archive.writestr("BTCUSDT-1m-2024-01.csv", "\n".join(lines) + "\n")
    return buffer.getvalue()


def provider_config(directory):
    return {
        "baseUrl": "https://example.test",
        "market": "spot",
        "interval": "1m",
        "keepArchives": True,
        "cacheDir": str(directory / "cache"),
    }


class BinanceTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)
        self.rows = [
            (1704067200000, "100", "101", "99", "100.5", "10"),
            (1704067260000, "100.5", "101.5", "100", "101", "12"),
            (1704067320000, "101", "102", "100.5", "101.5", "8"),
        ]
        self.payload = archive_bytes(self.rows)
        self.digest = hashlib.sha256(self.payload).hexdigest()

    def test_timestamp_magnitudes_are_normalized(self):
        self.assertEqual(binance.parse_timestamp("1704067200"), 1704067200000)
        self.assertEqual(binance.parse_timestamp("1704067200000"), 1704067200000)
        self.assertEqual(binance.parse_timestamp("1704067200000000"), 1704067200000)

    def test_extract_rows_keeps_normalized_columns(self):
        path = self.root / "BTCUSDT-1m-2024-01.zip"
        path.write_bytes(self.payload)
        rows = binance.extract_rows(path)
        self.assertEqual(len(rows), 3)
        self.assertEqual(rows[0], (1704067200000, "100", "101", "99", "100.5", "10"))

    def test_archive_urls_match_the_official_layout(self):
        monthly = binance.monthly_archive_url(
            "https://data.binance.vision/", "spot", "BTCUSDT", "1m", 2024, 1
        )
        self.assertEqual(
            monthly,
            "https://data.binance.vision/data/spot/monthly/klines/BTCUSDT/1m/BTCUSDT-1m-2024-01.zip",
        )
        daily = binance.daily_archive_url(
            "https://data.binance.vision", "spot", "BTCUSDT", "1m", date(2024, 1, 15)
        )
        self.assertEqual(
            daily,
            "https://data.binance.vision/data/spot/daily/klines/BTCUSDT/1m/BTCUSDT-1m-2024-01-15.zip",
        )

    def test_boundary_month_uses_daily_archives(self):
        urls = binance._archive_urls(
            "https://example.test",
            "spot",
            "BTCUSDT",
            "1m",
            date(2024, 1, 15),
            date(2024, 3, 1),
        )
        self.assertTrue(urls[0].endswith("BTCUSDT-1m-2024-01-15.zip"))
        self.assertTrue(urls[-1].endswith("BTCUSDT-1m-2024-02.zip"))
        self.assertEqual(len(urls), 17 + 1)

    def test_fetch_verifies_and_extracts_one_monthly_archive(self):
        calls = []

        def fake_get(url, timeout=60):
            calls.append(url)
            if url.endswith(".CHECKSUM"):
                return f"{self.digest}  BTCUSDT-1m-2024-01.zip\n".encode()
            return self.payload

        start = int(datetime(2024, 1, 1, tzinfo=timezone.utc).timestamp() * 1000)
        end = int(datetime(2024, 2, 1, tzinfo=timezone.utc).timestamp() * 1000)

        with mock.patch.object(binance, "_http_get", fake_get):
            result = binance.fetch(provider_config(self.root), {"datasetSymbol": "BTCUSDT"}, start, end)

        self.assertEqual(len(result.rows), 3)
        self.assertEqual(result.downloads, 1)
        self.assertEqual(result.skipped, 0)
        self.assertTrue((self.root / "cache" / "BTCUSDT-1m-2024-01.zip").exists())

    def test_verified_cached_archive_is_not_downloaded_again(self):
        calls = []

        def fake_get(url, timeout=60):
            calls.append(url)
            if url.endswith(".CHECKSUM"):
                return f"{self.digest}  BTCUSDT-1m-2024-01.zip\n".encode()
            return self.payload

        start = int(datetime(2024, 1, 1, tzinfo=timezone.utc).timestamp() * 1000)
        end = int(datetime(2024, 2, 1, tzinfo=timezone.utc).timestamp() * 1000)
        config = provider_config(self.root)
        asset = {"datasetSymbol": "BTCUSDT"}

        with mock.patch.object(binance, "_http_get", fake_get):
            binance.fetch(config, asset, start, end)
            calls.clear()
            binance.fetch(config, asset, start, end)

        self.assertFalse(any(url.endswith(".zip") for url in calls))

    def test_checksum_mismatch_is_rejected(self):
        def fake_get(url, timeout=60):
            if url.endswith(".CHECKSUM"):
                return f"{'0' * 64}  BTCUSDT-1m-2024-01.zip\n".encode()
            return self.payload

        start = int(datetime(2024, 1, 1, tzinfo=timezone.utc).timestamp() * 1000)
        end = int(datetime(2024, 2, 1, tzinfo=timezone.utc).timestamp() * 1000)

        with mock.patch.object(binance, "_http_get", fake_get):
            with self.assertRaises(ProviderError):
                binance.fetch(provider_config(self.root), {"datasetSymbol": "BTCUSDT"}, start, end)

        self.assertEqual(list((self.root / "cache").glob("*.part")), [])

    def test_missing_archive_is_counted_as_skipped(self):
        def fake_get(url, timeout=60):
            raise urllib.error.HTTPError(url, 404, "Not Found", {}, io.BytesIO(b""))

        start = int(datetime(2024, 1, 1, tzinfo=timezone.utc).timestamp() * 1000)
        end = int(datetime(2024, 2, 1, tzinfo=timezone.utc).timestamp() * 1000)

        with mock.patch.object(binance, "_http_get", fake_get):
            result = binance.fetch(provider_config(self.root), {"datasetSymbol": "BTCUSDT"}, start, end)

        self.assertEqual(result.rows, [])
        self.assertEqual(result.skipped, 1)

    def test_interrupted_cache_write_removes_the_partial_file(self):
        def fake_get(url, timeout=60):
            if url.endswith(".CHECKSUM"):
                return f"{self.digest}  BTCUSDT-1m-2024-01.zip\n".encode()
            return self.payload

        start = int(datetime(2024, 1, 1, tzinfo=timezone.utc).timestamp() * 1000)
        end = int(datetime(2024, 2, 1, tzinfo=timezone.utc).timestamp() * 1000)

        with mock.patch.object(binance, "_http_get", fake_get):
            with mock.patch("providers.binance.os.replace", side_effect=OSError("interrupted")):
                with self.assertRaises(OSError):
                    binance.fetch(provider_config(self.root), {"datasetSymbol": "BTCUSDT"}, start, end)

        self.assertEqual(list((self.root / "cache").glob("*.part")), [])


if __name__ == "__main__":
    unittest.main()
