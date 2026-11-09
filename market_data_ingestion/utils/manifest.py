"""Manifest management for the normalized historical datasets.

The manifest is the only machine-readable description of what was downloaded.
It is rewritten atomically and only after the CSV it describes has been
persisted, so a failed provider call can never replace valid metadata with a
false success.
"""

import json
import os
import tempfile
from pathlib import Path

from utils.json_store import sha256_file


def _empty_manifest() -> dict:
    return {"version": 1, "generatedAtMs": 0, "symbols": {}}


def load_manifest(path: Path) -> dict:
    """Load a manifest, or return an empty one when the file does not exist.

    A malformed manifest raises ``ValueError``. Overwriting it would silently
    lose the record of every dataset already on disk.
    """
    path = Path(path)
    if not path.exists():
        return _empty_manifest()
    try:
        with path.open("r", encoding="utf-8") as handle:
            manifest = json.load(handle)
    except json.JSONDecodeError as error:
        raise ValueError(f"invalid JSON in {path}: {error}") from error
    if not isinstance(manifest, dict) or not isinstance(manifest.get("symbols"), dict):
        raise ValueError(f"invalid manifest structure in {path}")
    manifest.setdefault("version", 1)
    manifest.setdefault("generatedAtMs", 0)
    return manifest


def save_manifest_atomic(path: Path, manifest: dict) -> None:
    """Write the manifest through a temporary file and atomic replacement."""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    descriptor, temporary_name = tempfile.mkstemp(
        prefix=path.name + ".", suffix=".tmp", dir=str(path.parent)
    )
    try:
        with os.fdopen(descriptor, "w", encoding="utf-8") as handle:
            json.dump(manifest, handle, indent=2, sort_keys=True)
            handle.write("\n")
            handle.flush()
            os.fsync(handle.fileno())
        os.replace(temporary_name, path)
    except BaseException:
        if os.path.exists(temporary_name):
            os.unlink(temporary_name)
        raise


def build_entry(asset: dict, provider: str, candles: list, csv_path: Path, updated_at_ms: int, interval: str) -> dict:
    """Describe one successfully persisted dataset."""
    if not candles:
        raise ValueError("cannot build a manifest entry for an empty dataset")
    return {
        "provider": provider,
        "datasetSymbol": asset["datasetSymbol"],
        "instrumentSymbol": asset["instrumentSymbol"],
        "quoteAsset": asset["quoteAsset"],
        "interval": interval,
        "fromMs": candles[0].timestamp_ms,
        "toMs": candles[-1].timestamp_ms,
        "rows": len(candles),
        "sha256": sha256_file(csv_path),
        "license": asset["license"],
        "updatedAtMs": updated_at_ms,
    }
