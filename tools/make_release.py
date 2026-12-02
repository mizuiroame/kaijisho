#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Puts a release's files in a folder: the .nro, the data zip with the license texts, each database alone as a .zst
(what the app downloads: GitHub's list of the release's files, with their SHA-256, is its manifest), the proper names
(JMnedict) only as a .zst, and the SHA-256 of them all.

    python3 -I tools/make_release.py data/out 20261201 data/dl KaiJisho.nro release

The same files give the same zip. The Spanish database is never included (docs/legal.md)."""
import hashlib
import shutil
import sqlite3
import sys
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import make_manifest  # noqa: E402
from kdb.database import FORMAT  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
PUBLISHED = ("core", "examples")
TOP = "kaijisho"
DATE = (2026, 1, 1, 0, 0, 0)  # Of every file in the zip.
DATA_LICENSES = {
    "licenses/CC-BY-SA-4.0.txt": "CC-BY-SA-4.0.txt",
    "licenses/CC-BY-SA-3.0.txt": "CC-BY-SA-3.0.txt",
    "licenses/CC-BY-2.0-FR.html": "CC-BY-2.0-FR.html",
    "edrdg_licence/licence.html": "EDRDG-licence.html",
}
ABOUT = """KaiJisho's data, made from the JMdict of {date}. Unzip it into sdmc:/switch/: the databases go to
sdmc:/switch/kaijisho/data/ (with the app elsewhere, to the data folder next to its config folder).

{core}
  {core_license}

{examples}
  {examples_license}

The files are under CC BY-SA 4.0: you may share and change them, also commercially, giving credit to these sources and
under the same license. JMdict, KANJIDIC2 and RADKFILE/KRADFILE are the property of the Electronic Dictionary Research
and Development Group: https://www.edrdg.org/wiki/index.php/JMdict-EDICT_Dictionary_Project and
https://www.edrdg.org/wiki/index.php/KANJIDIC_Project. What was done to them: https://github.com/mizuiroame/kaijisho
(docs/data.md and tools/). The texts of the licenses are in licenses/data; those of the app's parts, in licenses/app.
Provided as they are, without any warranty.
"""


def license_of(path: Path, package: str) -> str:
    db = sqlite3.connect(f"{path.resolve().as_uri()}?mode=ro&immutable=1", uri=True)
    meta = dict(db.execute("SELECT key, value FROM meta WHERE key IN ('package', 'license')"))
    db.close()
    if meta["package"] != package or package not in PUBLISHED:
        raise ValueError(f"{path.name} isn't to be published")
    return meta["license"]


def app_licenses() -> list[tuple[str, Path]]:
    texts = sorted(p for p in (ROOT / "third_party").iterdir() if p.suffix in (".txt", ".rst"))
    return [(f"{TOP}/licenses/app/{p.name}", p) for p in [ROOT / "LICENSE", *texts]]


def write_zip(out: Path, files: list[tuple[str, Path]], about: str) -> None:
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in [(f"{TOP}/data/README.txt", about.encode()), *((n, p.read_bytes()) for n, p in files)]:
            info = zipfile.ZipInfo(name, DATE)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            z.writestr(info, data)


def make(databases: Path, date: str, sources: Path, nro: Path, out: Path) -> list[Path]:
    out.mkdir(parents=True, exist_ok=True)
    paths = {p: databases / f"kd{FORMAT}-{p}-{date}.db" for p in PUBLISHED}
    licenses = {p: license_of(path, p) for p, path in paths.items()}
    about = ABOUT.format(date=f"{date[:4]}-{date[4:6]}-{date[6:]}", core=paths["core"].name, core_license=licenses["core"],
                         examples=paths["examples"].name, examples_license=licenses["examples"])
    files = [(f"{TOP}/data/{path.name}", path) for path in paths.values()]
    files += [(f"{TOP}/licenses/data/{name}", sources / source) for source, name in DATA_LICENSES.items()]
    archive = out / f"kaijisho-data{FORMAT}-{date}.zip"
    write_zip(archive, files + app_licenses(), about)
    shutil.copyfile(nro, out / nro.name)
    names = sorted(databases.glob(f"kd{FORMAT}-names-*.db"))[-1:]  # Its own date: JMnedict's.
    loose = [out / make_manifest.package(path, out)["file"] for path in [*paths.values(), *names]]
    made = [out / nro.name, archive, *loose]
    sums = "".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in made)
    (out / "SHA256SUMS").write_text(sums, encoding="utf-8", newline="\n")
    return made


def main() -> None:
    made = make(Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3]), Path(sys.argv[4]), Path(sys.argv[5]))
    for path in made:
        print(path.name, path.stat().st_size)
    print((made[0].parent / "SHA256SUMS").read_text(encoding="utf-8"), end="")


if __name__ == "__main__":
    main()
