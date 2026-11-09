"""Local-fixture tests for the Polygon provider (no network access)."""

import io
import os
import sys
import unittest
import urllib.error
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from providers import MissingCredentialsError, ProviderError, polygon

START = 1704067200000
END = 1704153600000


def payload(first_timestamp=START):
    return {
        "status": "OK",
        "results": [
            {"t": first_timestamp, "o": 100, "h": 101, "l": 99, "c": 100.5, "v": 10},
        ],
    }


class PolygonTests(unittest.TestCase):
    def setUp(self):
        self.config = {
            "baseUrl": "https://example.test",
            "apiKeyEnv": "POLYGON_API_KEY",
            "requestDelaySeconds": 0,
        }

    def test_missing_environment_variable_raises_missing_credentials(self):
        with mock.patch.dict(os.environ, {"POLYGON_API_KEY": ""}):
            with self.assertRaises(MissingCredentialsError):
                polygon.fetch(self.config, {"datasetSymbol": "AAPL"}, START, END)

    def test_results_are_normalized_and_pagination_is_followed(self):
        pages = [
            {
                "status": "OK",
                "results": [{"t": START, "o": 100, "h": 101, "l": 99, "c": 100.5, "v": 10}],
                "next_url": "https://example.test/next",
            },
            {
                "status": "OK",
                "results": [{"t": START + 60000, "o": 100.5, "h": 101.5, "l": 100, "c": 101, "v": 5}],
            },
        ]
        calls = []

        def fake_get(url, timeout=60):
            calls.append(url)
            return pages.pop(0)

        with mock.patch.dict(os.environ, {"POLYGON_API_KEY": "test-key"}):
            with mock.patch.object(polygon, "_http_get_json", fake_get):
                result = polygon.fetch(self.config, {"datasetSymbol": "AAPL"}, START, END)

        self.assertEqual(len(result.rows), 2)
        self.assertEqual(result.downloads, 2)
        self.assertEqual(result.rows[0], (START, 100, 101, 99, 100.5, 10))
        self.assertIn("apiKey=", calls[1])

    def test_error_status_is_reported(self):
        def fake_get(url, timeout=60):
            return {"status": "ERROR", "error": "plan does not include aggregates"}

        with mock.patch.dict(os.environ, {"POLYGON_API_KEY": "test-key"}):
            with mock.patch.object(polygon, "_http_get_json", fake_get):
                with self.assertRaises(ProviderError) as context:
                    polygon.fetch(self.config, {"datasetSymbol": "AAPL"}, START, END)

        self.assertIn("plan does not include aggregates", str(context.exception))

    def test_forbidden_response_mentions_the_api_key(self):
        def fake_urlopen(request, timeout=60):
            raise urllib.error.HTTPError(
                request.full_url, 403, "Forbidden", {}, io.BytesIO(b'{"error":"forbidden"}')
            )

        with mock.patch.dict(os.environ, {"POLYGON_API_KEY": "test-key"}):
            with mock.patch("urllib.request.urlopen", fake_urlopen):
                with self.assertRaises(ProviderError) as context:
                    polygon.fetch(self.config, {"datasetSymbol": "AAPL"}, START, END)

        self.assertIn("POLYGON_API_KEY", str(context.exception))

    def test_build_url_uses_the_official_aggregates_path(self):
        url = polygon.build_url("https://api.polygon.io", "GOOGL", START, END, "key")
        self.assertIn("/v2/aggs/ticker/GOOGL/range/1/minute/2024-01-01/2024-01-02", url)
        self.assertIn("adjusted=true", url)
        self.assertIn("apiKey=key", url)


if __name__ == "__main__":
    unittest.main()
