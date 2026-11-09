"""Unit tests for JSON reading, atomic writing and incremental merging."""

import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from utils import json_store
from utils.validation import Candle


def candle(timestamp_ms, price=100.0, volume=10.0):
    return Candle(timestamp_ms, price, price + 1.0, price - 1.0, price + 0.5, volume)


class JsonStoreTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.path = Path(self.directory.name) / "AAA_1m.json"

    def test_write_and_read_round_trip(self):
        candles = [candle(1704067200000, 42283.10), candle(1704067260000, 42290.25)]
        digest = json_store.write_candles_atomic(self.path, candles, symbol="AAA", timeframe="1m")

        loaded, rejected, duplicates, errors = json_store.read_candles(self.path)
        self.assertEqual(loaded, candles)
        self.assertEqual(rejected, 0)
        self.assertEqual(duplicates, 0)
        self.assertEqual(errors, [])
        self.assertEqual(digest, json_store.sha256_file(self.path))

    def test_wrong_structure_raises_instead_of_overwriting(self):
        self.path.write_text("not json", encoding="utf-8")
        with self.assertRaises(ValueError):
            json_store.read_candles(self.path)

    def test_missing_file_returns_empty(self):
        candles, rejected, duplicates, errors = json_store.read_candles(self.path)
        self.assertEqual((candles, rejected, duplicates, errors), ([], 0, 0, []))

    def test_atomic_write_preserves_original_on_failure(self):
        json_store.write_candles_atomic(self.path, [candle(1704067200000)])
        original = self.path.read_bytes()

        with mock.patch("utils.json_store.os.replace", side_effect=OSError("disk full")):
            with self.assertRaises(OSError):
                json_store.write_candles_atomic(self.path, [candle(1704067260000)])

        self.assertEqual(self.path.read_bytes(), original)
        self.assertEqual(list(self.path.parent.glob("*.tmp")), [])

    def test_merge_prefers_incoming_and_removes_duplicates(self):
        existing = [candle(1704067200000, 100.0), candle(1704067260000, 101.0)]
        incoming = [candle(1704067260000, 999.0), candle(1704067320000, 102.0)]
        merged, duplicates = json_store.merge_candles(existing, incoming, cutoff_ms=0)

        self.assertEqual(duplicates, 1)
        self.assertEqual([item.timestamp_ms for item in merged], [1704067200000, 1704067260000, 1704067320000])
        self.assertEqual(merged[1].open, 999.0)

    def test_merge_drops_rows_outside_the_window(self):
        existing = [candle(1000), candle(5000)]
        merged, _ = json_store.merge_candles(existing, [], cutoff_ms=4000)
        self.assertEqual([item.timestamp_ms for item in merged], [5000])

    def test_merge_counts_duplicates_inside_incoming_batch(self):
        incoming = [candle(5000, 1.0), candle(5000, 2.0)]
        merged, duplicates = json_store.merge_candles([], incoming, cutoff_ms=0)
        self.assertEqual(duplicates, 1)
        self.assertEqual(len(merged), 1)
        self.assertEqual(merged[0].open, 2.0)


if __name__ == "__main__":
    unittest.main()
