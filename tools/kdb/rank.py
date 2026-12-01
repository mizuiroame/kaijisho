# SPDX-License-Identifier: AGPL-3.0-or-later
"""How early a word is shown: 0 (first) to MAX_RANK, from JMdict's own marks."""
import re

UNMARKED = 100
NF_BASE = 50
BONUS = {"ichi1": 35, "spec1": 20, "spec2": 10, "ichi2": 5}
NF_WITHOUT = {"ichi1": 5, "spec1": 15, "gai1": 24, "news1": 24}  # Words that the newspapers' list doesn't have.
OTHER_FORM_PENALTY = 15      # A form without marks of a word that has them,
OTHER_FORM_BEST = 60         # and the best it can be.
AFFIX_PENALTY = 10           # Suffixes, counters and prefixes.
ROUGH_PENALTY = 15
LOAN_PENALTY = 15            # By meaning only: "house" is 家 before ハウス.
USUALLY_KANA_BONUS = 15      # The reading of a word usually written in kana.
IRREGULAR_PENALTY = 30       # Irregular, out-dated, rare or search-only forms.
OLD_SENSES_PENALTY = 20
MAX_RANK = 200
IRREGULAR = {"iK", "ik", "io", "oK", "ok", "rK", "rk", "sK", "sk"}
SEARCH_ONLY = {"sK", "sk"}
OLD = {"arch", "obs", "rare"}
AFFIXES = {"suf", "pref", "ctr", "n-suf", "n-pref"}
ROUGH = {"male", "vulg", "sl", "derog", "X", "net-sl", "m-sl"}
NF = re.compile(r"nf\d\d$")


def marks_rank(marks: list[str]) -> int:
    listed = [int(mark[2:]) for mark in marks if NF.match(mark)] or [NF_WITHOUT[m] for m in marks if m in NF_WITHOUT]
    rank = NF_BASE + min(listed) if listed else UNMARKED
    return max(0, rank - sum(BONUS.get(mark, 0) for mark in marks))


def sense_penalty(entry: dict) -> int:
    """For what the word is, whatever the form."""
    first = entry["senses"][0]
    penalty = OLD_SENSES_PENALTY if all(OLD & set(sense["misc"]) for sense in entry["senses"]) else 0
    penalty += AFFIX_PENALTY if set(first["pos"]) <= AFFIXES else 0
    return penalty + (ROUGH_PENALTY if ROUGH & set(first["misc"]) else 0)


def entry_rank(entry: dict) -> int:
    """Of the word by its meaning."""
    forms = entry["kanji"] + entry["kana"]
    loan = LOAN_PENALTY if any("gai1" in f["pri"] for f in forms) else 0
    return min(MAX_RANK, min(marks_rank(f["pri"]) for f in forms) + sense_penalty(entry) + loan)


def form_rank(form: dict, entry: dict) -> int:
    best = min(marks_rank(f["pri"]) for f in entry["kanji"] + entry["kana"])
    if form["pri"]:
        rank = marks_rank(form["pri"])
    else:
        rank = min(UNMARKED, max(OTHER_FORM_BEST, best + OTHER_FORM_PENALTY))
    rank += IRREGULAR_PENALTY if IRREGULAR & set(form["inf"]) else 0
    if any(form is kana for kana in entry["kana"]) and "uk" in entry["senses"][0]["misc"]:
        rank = max(0, rank - USUALLY_KANA_BONUS)
    return min(MAX_RANK, rank + sense_penalty(entry))
