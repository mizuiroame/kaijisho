# SPDX-License-Identifier: AGPL-3.0-or-later
"""How early a word is shown: 0 (first) to MAX_RANK, from JMdict's own marks."""
import re

UNMARKED = 100
NF_BASE = 50
BONUS = {"ichi1": 35, "spec1": 20, "gai1": 20, "news1": 10, "spec2": 10, "ichi2": 5, "gai2": 5}
OTHER_FORM_PENALTY = 15      # A form without marks of a word that has them.
IRREGULAR_PENALTY = 30       # Irregular, out-dated, rare or search-only forms.
OLD_SENSES_PENALTY = 20
MAX_RANK = 200
IRREGULAR = {"iK", "ik", "io", "oK", "ok", "rK", "rk", "sK", "sk"}
SEARCH_ONLY = {"sK", "sk"}
OLD = {"arch", "obs", "rare"}
NF = re.compile(r"nf\d\d$")


def marks_rank(marks: list[str]) -> int:
    rank = UNMARKED
    for mark in marks:
        if NF.match(mark):
            rank = min(rank, NF_BASE + int(mark[2:]))
    return max(0, rank - sum(BONUS.get(mark, 0) for mark in marks))


def all_old(entry: dict) -> bool:
    return all(OLD & set(sense["misc"]) for sense in entry["senses"])


def entry_rank(entry: dict) -> int:
    best = min(marks_rank(f["pri"]) for f in entry["kanji"] + entry["kana"])
    return best + (OLD_SENSES_PENALTY if all_old(entry) else 0)


def form_rank(form: dict, entry: dict) -> int:
    best = min(marks_rank(f["pri"]) for f in entry["kanji"] + entry["kana"])
    rank = marks_rank(form["pri"]) if form["pri"] else min(UNMARKED, best + OTHER_FORM_PENALTY)
    if IRREGULAR & set(form["inf"]):
        rank += IRREGULAR_PENALTY
    return min(MAX_RANK, rank + (OLD_SENSES_PENALTY if all_old(entry) else 0))
