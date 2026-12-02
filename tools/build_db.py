#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Builds KaiJisho's databases from the downloaded sources (see docs/data.md):

    python3 -I tools/build_db.py data/dl data/out [core|examples|spanish|names ...]

The same sources give the same files, byte for byte. Unknown marks or elements stop it."""
import argparse
import gzip
import hashlib
import json
import logging
import re
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))  # -I leaves the script's folder out.

from kdb import database, packages  # noqa: E402

CONVERTER_VERSION = 2
LICENSE = ("CC BY-SA 4.0. Contains JMdict, KANJIDIC2 and RADKFILE/KRADFILE, property of the Electronic Dictionary "
           "Research and Development Group, used in conformance with the Group's licence "
           "(https://www.edrdg.org/edrdg/licence.html), and KanjiVG, (c) Ulrich Apel, CC BY-SA 3.0 "
           "(https://kanjivg.tagaini.net), converted by KaiJisho. The JLPT levels are estimates, from Jonathan Waller's JLPT "
           "Resources (http://www.tanos.co.uk/jlpt/, CC BY), with words as matched by yomitan-jlpt-vocab, CC BY-SA 4.0 "
           "(https://github.com/stephenmk/yomitan-jlpt-vocab).")
EXAMPLES_LICENSE = ("CC BY-SA 4.0. Which word each sentence belongs to comes from JMdict, property of the Electronic "
                    "Dictionary Research and Development Group (https://www.edrdg.org/edrdg/licence.html). The "
                    "sentences are Tatoeba's (https://tatoeba.org), CC BY 2.0 FR, by the author given with each one.")
NAMES_LICENSE = ("CC BY-SA 4.0. Contains JMnedict, property of the Electronic Dictionary Research and Development "
                 "Group, used in conformance with the Group's licence (https://www.edrdg.org/edrdg/licence.html), "
                 "converted by KaiJisho.")
SPANISH_LICENSE = ("NOT FOR DISTRIBUTION: the Spanish glosses of JMdict and the Spanish meanings of KANJIDIC2 are "
                   "under their compilers' own copyright, not cleared yet.")
PACKAGES = {
    "core": (packages.build_core, LICENSE),
    "examples": (packages.build_examples, EXAMPLES_LICENSE),
    "spanish": (packages.build_spanish, SPANISH_LICENSE),
    "names": (packages.build_names, NAMES_LICENSE),
}
# The file each package's date is read from: (folder/file, its "created" line).
DATE_OF = {"core": ("JMdict_e/JMdict_e.gz", "JMdict"), "examples": ("JMdict_e_examp/JMdict_e_examp.gz", "JMdict"),
           "spanish": ("JMdict/JMdict.gz", "JMdict"), "names": ("JMnedict/JMnedict.xml.gz", "JMnedict")}


def sha256(path: Path) -> str:
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def source_hashes(sources: Path) -> str:
    found = {f"{p.parent.name}/{p.name}": sha256(p) for p in sorted(sources.glob("*/*.gz"))
             + sorted(sources.glob("*/*.zip")) + sorted(sources.glob("*/*.bz2")) + sorted(sources.glob("jlpt_words/*"))
             + sorted(sources.glob("waller_kanji/*"))}
    return json.dumps(found, sort_keys=True)


def data_date(sources: Path, package: str) -> str:
    file, title = DATE_OF[package]
    with gzip.open(sources / file, "rt", encoding="utf-8") as f:
        return re.search(title + r" created: (\d{4})-(\d\d)-(\d\d)", f.read(1 << 17)).expand(r"\1\2\3")


def build(package: str, sources: Path, out: Path, hashes: str) -> dict:
    function, notice = PACKAGES[package]
    path = out / f"kd{database.FORMAT}-{package}-{data_date(sources, package)}.db"
    started = time.monotonic()
    logging.info("%s:", path.name)
    meta = {"converter": CONVERTER_VERSION, "license": notice, "sources": hashes}
    function(sources, path, meta, lambda name, value: logging.info("  %-44s %s", name, value))
    result = {"file": path.name, "size": path.stat().st_size, "sha256": sha256(path)}
    logging.info("  %-44s %s", "bytes", result["size"])
    logging.info("  %-44s %s", "sha256", result["sha256"])
    logging.info("  %-44s %.0f", "seconds", time.monotonic() - started)
    return result


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sources", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("packages", nargs="*", help="all of them by default")
    args = parser.parse_args()
    if unknown := set(args.packages) - set(PACKAGES):
        parser.error(f"unknown packages: {unknown}")
    logging.basicConfig(level=logging.INFO, format="%(message)s", stream=sys.stdout)
    args.out.mkdir(parents=True, exist_ok=True)
    hashes = source_hashes(args.sources)
    for package in args.packages or PACKAGES:
        build(package, args.sources, args.out, hashes)


if __name__ == "__main__":
    main()
