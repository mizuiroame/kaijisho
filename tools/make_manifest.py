#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Compresses the databases to publish and writes manifest.json, what the app will look at for new data:

    python3 -I tools/make_manifest.py data/out 20261201 data/release

The Spanish package is never included: its license isn't clear (docs/legal.md)."""
import hashlib
import json
import sqlite3
import sys
from pathlib import Path

import zstandard

sys.path.insert(0, str(Path(__file__).resolve().parent))

from kdb.database import FORMAT  # noqa: E402

PUBLISHED = ("core", "examples")
LOOSE = (*PUBLISHED, "names")  # Names: only as a loose .zst, downloaded when wanted.
LEVEL = 19


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def meta(path: Path) -> dict:
    db = sqlite3.connect(f"{path.resolve().as_uri()}?mode=ro&immutable=1", uri=True)
    found = dict(db.execute("SELECT key, value FROM meta WHERE key IN ('package', 'jmdict_date', 'license')"))
    found["format"] = db.execute("PRAGMA user_version").fetchone()[0]
    db.close()
    return found


def package(source: Path, out: Path) -> dict:
    about = meta(source)
    if about["package"] not in LOOSE:
        raise ValueError(f"{source.name} isn't to be published")
    raw = source.read_bytes()
    packed = zstandard.ZstdCompressor(level=LEVEL, write_checksum=True, write_content_size=True).compress(raw)
    name = source.name + ".zst"
    (out / name).write_bytes(packed)
    return {"package": about["package"], "format": about["format"], "date": about["jmdict_date"],
            "license": about["license"], "file": name, "size": len(packed), "sha256": sha256(packed),
            "unpacked_file": source.name, "unpacked_size": len(raw), "unpacked_sha256": sha256(raw)}


def make(folder: Path, date: str, out: Path) -> dict:
    out.mkdir(parents=True, exist_ok=True)
    manifest = {"manifest": 1, "packages": [package(folder / f"kd{FORMAT}-{p}-{date}.db", out) for p in PUBLISHED]}
    (out / "manifest.json").write_text(json.dumps(manifest, indent=1) + "\n", encoding="utf-8", newline="\n")
    return manifest


def main() -> None:
    for item in make(Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3]))["packages"]:
        print(item["file"], item["size"], item["sha256"])


if __name__ == "__main__":
    main()
