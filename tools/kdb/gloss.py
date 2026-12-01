# SPDX-License-Identifier: AGPL-3.0-or-later
"""The order of the glosses in the full text index: its row numbers go from the best to the worst."""
import re
from typing import NamedTuple

PARENTHESES = re.compile(r"\([^)]*\)")
WORD = re.compile(r"\w+")
LEADING = {"eng": {"to", "a", "an", "the"}, "spa": {"el", "la", "los", "las", "un", "una", "unos", "unas"}}
WORDS_COST = 25          # Each word over the first.
SENSE_COST = 12          # Each sense after the first.
GLOSS_COST = 3
MAX_STEPS = 12


class Gloss(NamedTuple):
    cost: int
    entry: int
    order: int
    text: str


def word_count(text: str, lang: str) -> int:
    """Words out of parentheses, without a leading "to" or article: "to eat (a meal)" is one."""
    words = [w.lower() for w in WORD.findall(PARENTHESES.sub(" ", text))]
    if len(words) > 1 and words[0] in LEADING[lang]:
        words = words[1:]
    return max(1, len(words))


def gloss_cost(text: str, lang: str, sense: int, position: int, rank: int) -> int:
    words = min(word_count(text, lang) - 1, MAX_STEPS)
    return rank + WORDS_COST * words + SENSE_COST * min(sense, MAX_STEPS) + GLOSS_COST * min(position, MAX_STEPS)


def entry_glosses(entry_id: int, senses: list[list[tuple]], lang: str, rank: int) -> list[Gloss]:
    out = []
    for s, glosses in enumerate(senses):
        for g, (_, text) in enumerate(glosses):
            out.append(Gloss(gloss_cost(text, lang, s, g, rank), entry_id, len(out), text))
    return out
