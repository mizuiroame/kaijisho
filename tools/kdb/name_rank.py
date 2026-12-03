# SPDX-License-Identifier: AGPL-3.0-or-later
"""The order the proper names are numbered in: the most used first, worked out from JMnedict itself.

JMnedict has no frequencies, and no source of them we know of can be shipped (docs/data.md). But its full names of
people (type "person") show which surnames and given names people have: 田中角栄 たなかかくえい is 田中 たなか and
角栄 かくえい, each a name of its own. Its other names (places, stations, companies...) show which ones others are
made from: 東京駅 とうきょうえき starts with 東京 とうきょう. A name comes as early as its writing and reading are
used that way; ties go to the names JMnedict marks as well known, then to those written with kanji, then to
JMnedict's own order."""
from collections import Counter
from collections.abc import Iterator

from .norm import normalize

Pair = tuple[str, str]


def pairs(entry: dict) -> Iterator[Pair]:
    """Each (writing, reading) of a name, by their keys; a name without kanji is written as it's read."""
    for written in entry["kanji"] or entry["kana"]:
        for reading in entry["kana"]:
            yield normalize(written), normalize(reading)


def _splits(written: str, reading: str) -> Iterator[tuple[Pair, Pair]]:
    for i in range(1, len(written)):
        for j in range(1, len(reading)):
            yield (written[:i], reading[:j]), (written[i:], reading[j:])


def uses(entries: list[dict]) -> Counter:
    """How many times each (writing, reading) starts a name with kanji, or is a part of a person's full name."""
    known = {pair for entry in entries for pair in pairs(entry)}
    count: Counter = Counter()
    for entry in entries:
        if not entry["kanji"]:
            continue
        person = "person" in entry["types"]
        for written, reading in pairs(entry):
            for head, tail in _splits(written, reading):
                if not person:
                    count[head] += 1
                elif head in known and tail in known:
                    count[head] += 1
                    count[tail] += 1
    return count


def ranked(entries: list[dict]) -> list[dict]:
    """The entries, the most used first."""
    count = uses(entries)

    def key(entry: dict) -> tuple:
        score = max(count[pair] for pair in pairs(entry))
        return -score, not entry.get("marked"), not entry["kanji"], entry["id"]

    return sorted(entries, key=key)
