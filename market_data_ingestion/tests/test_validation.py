"""Unit tests for the shared OHLCV validation rules."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from utils.validation import validate_row, validate_rows


class ValidationTests(unittest.TestCase):
    def test_valid_row_is_accepted(self):
        candle, error = validate_row(["1704067200000", "100", "101", "99", "100.5", "10"])
        self.assertIsNone(error)
        self.assertEqual(candle.timestamp_ms, 1704067200000)
        self.assertEqual(candle.open, 100.0)
        self.assertEqual(candle.volume, 10.0)

    def test_high_below_close_is_rejected(self):
        _, error = validate_row(["1704067200000", "100", "99.5", "99", "100.5", "10"])
        self.assertIn("high", error)

    def test_low_above_open_is_rejected(self):
        _, error = validate_row(["1704067200000", "100", "101", "100.5", "100.2", "10"])
        self.assertIn("low", error)

    def test_negative_volume_is_rejected(self):
        _, error = validate_row(["1704067200000", "100", "101", "99", "100", "-1"])
        self.assertIn("volume", error)

    def test_non_numeric_value_is_rejected(self):
        _, error = validate_row(["1704067200000", "100", "oops", "99", "100", "10"])
        self.assertIn("non-numeric", error)

    def test_missing_fields_are_rejected(self):
        _, error = validate_row(["1704067200000", "100", "101"])
        self.assertIn("expected 6 fields", error)

    def test_duplicate_timestamp_keeps_last_value(self):
        rows = [
            ("1704067200000", "100", "101", "99", "100", "10"),
            ("1704067200000", "200", "201", "199", "200", "20"),
        ]
        candles, rejected, duplicates, errors = validate_rows(rows)
        self.assertEqual(rejected, 0)
        self.assertEqual(duplicates, 1)
        self.assertEqual(len(candles), 1)
        self.assertEqual(candles[0].open, 200.0)
        self.assertEqual(errors, [])

    def test_rows_are_sorted_and_bad_rows_reported(self):
        rows = [
            ("1704067320000", "101", "102", "100", "101", "10"),
            ("bad", "100", "101", "99", "100", "10"),
            ("1704067260000", "100", "101", "99", "100", "10"),
        ]
        candles, rejected, duplicates, errors = validate_rows(rows)
        self.assertEqual([candle.timestamp_ms for candle in candles], [1704067260000, 1704067320000])
        self.assertEqual(rejected, 1)
        self.assertEqual(duplicates, 0)
        self.assertEqual(len(errors), 1)

    def test_reported_errors_are_capped(self):
        rows = [("bad", "1", "1", "1", "1", "1") for _ in range(25)]
        _, rejected, _, errors = validate_rows(rows)
        self.assertEqual(rejected, 25)
        self.assertEqual(len(errors), 20)


if __name__ == "__main__":
    unittest.main()
