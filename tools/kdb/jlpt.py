# SPDX-License-Identifier: AGPL-3.0-or-later
"""Estimated JLPT levels. There are no official lists since 2010: these are Jonathan Waller's (tanos.co.uk, CC BY).

Words: stephenmk/yomitan-jlpt-vocab (CC BY-SA 4.0), Waller's lists with each word's number in JMdict.
Kanji: Waller's lists, as they're kept by OpenJLPT (sources/waller, unchanged)."""
import csv
import json
from pathlib import Path

from . import DataError

LEVELS = range(1, 6)  # N1, the hardest, to N5.


def read_words(folder: Path) -> dict[int, int]:
    """JMdict's number -> level; a word of several levels has the easiest. A few words have no number."""
    found: dict[int, int] = {}
    for level in LEVELS:
        with (folder / f"n{level}.csv").open(encoding="utf-8", newline="") as f:
            rows = csv.DictReader(f)
            if rows.fieldnames is None or "jmdict_seq" not in rows.fieldnames:
                raise DataError(f"n{level}.csv has no jmdict_seq")
            for row in rows:
                if row["jmdict_seq"].isdigit():
                    entry = int(row["jmdict_seq"])
                    found[entry] = max(level, found.get(entry, 0))
    return found


def read_kanji(folder: Path) -> dict[str, int]:
    found: dict[str, int] = {}
    for level in LEVELS:
        for item in json.loads((folder / f"kanji-eng-n{level}.json").read_text(encoding="utf-8")):
            char = item["front"]
            if len(char) != 1:
                raise DataError(f"not a kanji: {char!r}")
            found[char] = max(level, found.get(char, 0))
    return found
