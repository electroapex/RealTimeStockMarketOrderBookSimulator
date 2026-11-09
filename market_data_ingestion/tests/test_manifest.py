"""Unit tests for manifest loading, entry building and atomic saves."""

import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from utils import json_store, manifest as manifest_utils
from utils.validation import Candle


class ManifestTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.directory_path = Path(self.directory.name)
        self.path = self.directory_path / "manifest.json"

    def test_missing_manifest_returns_empty_structure(self):
        self.assertEqual(
            manifest_utils.load_manifest(self.path),
            {"version": 1, "generatedAtMs": 0, "symbols": {}},
        )

    def test_save_and_load_round_trip(self):
        manifest = {"version": 1, "generatedAtMs": 123, "symbols": {"AAA": {"rows": 2}}}
        manifest_utils.save_manifest_atomic(self.path, manifest)
        self.assertEqual(manifest_utils.load_manifest(self.path), manifest)

    def test_malformed_manifest_raises(self):
        self.path.write_text("{not json", encoding="utf-8")
        with self.assertRaises(ValueError):
            manifest_utils.load_manifest(self.path)

    def test_build_entry_records_checksum_and_coverage(self):
        csv_path = self.directory_path / "AAA_1m.json"
        candles = [
            Candle(1000, 1.0, 2.0, 0.5, 1.5, 10.0),
            Candle(2000, 1.5, 3.0, 1.0, 2.5, 20.0),
        ]
        digest = json_store.write_candles_atomic(csv_path, candles)
        asset = {
            "datasetSymbol": "AAA",
            "instrumentSymbol": "AAA",
            "quoteAsset": "USD",
            "license": "test-license",
        }

        entry = manifest_utils.build_entry(asset, "fake", candles, csv_path, 9999, "1m")
        self.assertEqual(entry["rows"], 2)
        self.assertEqual(entry["fromMs"], 1000)
        self.assertEqual(entry["toMs"], 2000)
        self.assertEqual(entry["sha256"], digest)
        self.assertEqual(entry["provider"], "fake")
        self.assertEqual(entry["updatedAtMs"], 9999)

    def test_atomic_save_preserves_old_manifest_on_failure(self):
        manifest_utils.save_manifest_atomic(self.path, {"version": 1, "generatedAtMs": 1, "symbols": {}})
        original = self.path.read_bytes()

        with mock.patch("utils.manifest.os.replace", side_effect=OSError("disk full")):
            with self.assertRaises(OSError):
                manifest_utils.save_manifest_atomic(
                    self.path, {"version": 1, "generatedAtMs": 2, "symbols": {}}
                )

        self.assertEqual(self.path.read_bytes(), original)
        self.assertEqual(list(self.path.parent.glob("*.tmp")), [])


if __name__ == "__main__":
    unittest.main()
