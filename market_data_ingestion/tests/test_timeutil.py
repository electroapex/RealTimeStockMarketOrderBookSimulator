"""Unit tests for the UTC window helpers."""

import sys
import unittest
from datetime import datetime, timezone
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from utils import timeutil


class TimeUtilTests(unittest.TestCase):
    def test_one_year_cutoff_uses_a_calendar_year(self):
        now = datetime(2026, 11, 9, 12, 0, tzinfo=timezone.utc)
        cutoff = timeutil.one_year_cutoff_ms(now)
        self.assertEqual(
            timeutil.ms_to_datetime(cutoff),
            datetime(2025, 11, 9, 12, 0, tzinfo=timezone.utc),
        )

    def test_leap_day_falls_back_to_february_28(self):
        now = datetime(2024, 2, 29, 12, 0, tzinfo=timezone.utc)
        cutoff = timeutil.one_year_cutoff_ms(now)
        self.assertEqual(
            timeutil.ms_to_datetime(cutoff),
            datetime(2023, 2, 28, 12, 0, tzinfo=timezone.utc),
        )

    def test_naive_datetime_is_rejected(self):
        with self.assertRaises(ValueError):
            timeutil.one_year_cutoff_ms(datetime(2026, 1, 1))

    def test_month_bounds_handles_december(self):
        start, next_month = timeutil.month_bounds(2026, 12)
        self.assertEqual(start.isoformat(), "2026-12-01")
        self.assertEqual(next_month.isoformat(), "2027-01-01")

    def test_format_ms_is_readable(self):
        self.assertEqual(timeutil.format_ms(1704067200000), "2024-01-01 00:00:00 UTC")
        self.assertEqual(timeutil.format_ms(0), "none")


if __name__ == "__main__":
    unittest.main()
