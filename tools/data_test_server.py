#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""A stand-in for GitHub's latest release, for the console test of the dictionary's download (a test build made with
-DKAIJISHO_DATA_TEST asks it instead of GitHub). Writes, under SITE, the API's answer and the release's .zst files,
made from data/out, as GitHub would serve them:

    python3 -I tools/data_test_server.py SITE BASE DATE [CONFIG]

    SITE    the folder a web server serves, e.g. build/data-test-site
    BASE    how the console reaches it, e.g. http://192.168.0.10:8099
    DATE    the date the files are named with, e.g. 20261201; another date makes "newer data" of the same files
    CONFIG  optional: also writes BASE there (the test copy's config/test-server.txt)

Then: docker run -d --name kaijisho-data-test -p 8099:8000 -v "<SITE>:/srv:ro" -w /srv python:3-alpine
python -m http.server 8000"""
import hashlib
import json
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import make_manifest  # noqa: E402
from kdb.database import FORMAT  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
SOURCE_DATE = "20261201"  # Of the databases in data/out (the newest of each is used).
OWNER, REPO, TAG = "mizuiroame", "kaijisho", "v0.3.0"  # The test build's version: no new version is offered.
FAKE_NRO_SHA = "0" * 64   # The update check needs a KaiJisho.nro in the release; it's never downloaded.


def packed(folder: Path, date: str) -> list[Path]:
    """The .zst of each published package named with date, made once from data/out and copied for other dates. The
    proper names only when data/out has them (build_db.py ... names)."""
    folder.mkdir(parents=True, exist_ok=True)
    files = []
    for package in make_manifest.LOOSE:
        target = folder / f"kd{FORMAT}-{package}-{date}.db.zst"
        made = sorted(folder.glob(f"kd{FORMAT}-{package}-*.db.zst"))
        sources = sorted((ROOT / "data/out").glob(f"kd{FORMAT}-{package}-*.db"))
        if package not in make_manifest.PUBLISHED and not made and not sources:
            continue
        source = sources[-1] if sources else ROOT / "data/out" / f"kd{FORMAT}-{package}-{SOURCE_DATE}.db"
        if not target.exists() and made:
            shutil.copyfile(made[0], target)
        elif not target.exists():
            name = make_manifest.package(source, folder)["file"]
            (folder / name).rename(target)
        files.append(target)
    return files


def asset(base: str, path: Path, digest: str, size: int) -> dict:
    return {"name": path.name, "size": size, "digest": f"sha256:{digest}",
            "browser_download_url": f"{base}/{OWNER}/{REPO}/releases/download/{TAG}/{path.name}"}


def main() -> None:
    site, base, date = Path(sys.argv[1]), sys.argv[2].rstrip("/"), sys.argv[3]
    if not base.startswith("http://") or len(date) != 8 or not date.isdigit():
        raise SystemExit(__doc__)
    files = packed(site / OWNER / REPO / "releases/download" / TAG, date)
    assets = [asset(base, p, hashlib.sha256(p.read_bytes()).hexdigest(), p.stat().st_size) for p in files]
    assets.append(asset(base, Path("KaiJisho.nro"), FAKE_NRO_SHA, 1))
    answer = {"tag_name": TAG, "draft": False, "prerelease": False, "assets": assets}
    latest = site / "repos" / OWNER / REPO / "releases/latest"
    latest.parent.mkdir(parents=True, exist_ok=True)
    latest.write_text(json.dumps(answer, indent=1) + "\n", encoding="utf-8", newline="\n")
    if len(sys.argv) > 4:
        Path(sys.argv[4]).write_text(base + "\n", encoding="utf-8", newline="\n")
    for item in assets:
        print(item["name"], item["size"], item["browser_download_url"])


if __name__ == "__main__":
    main()
