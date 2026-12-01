# SPDX-License-Identifier: AGPL-3.0-or-later
"""The order of the glosses in the full text index: its row numbers go from the best to the worst, and
have the word in them, so that finding it reads nothing else."""
import re
from typing import NamedTuple

from . import DataError

PARENTHESES = re.compile(r"\([^)]*\)")
WORD = re.compile(r"\w+")
LEADING = {"eng": {"to", "a", "an", "the"}, "spa": {"el", "la", "los", "las", "un", "una", "unos", "unas"}}
WORDS_COST = 40          # Each word over the first.
ASIDE_COST = 4           # Each word in parentheses.
SENSE_COST = 20          # Each sense after the first.
GLOSS_COST = 6
MAX_STEPS = 12
# A row number: cost, entry and which of its glosses (KD_GLOSS_ENTRY_* in source/kd_gloss.c).
ENTRY_BITS, ORDER_BITS = 24, 7


class Gloss(NamedTuple):
    cost: int
    entry: int
    order: int
    text: str

    @property
    def row(self) -> int:
        if self.entry >> ENTRY_BITS or self.order >> ORDER_BITS:
            raise DataError(f"entry {self.entry} doesn't fit in the row numbers")
        return (self.cost << ENTRY_BITS | self.entry) << ORDER_BITS | self.order


def word_count(text: str, lang: str) -> int:
    """Words out of parentheses, without a leading "to" or article: "to eat (a meal)" is one."""
    words = [w.lower() for w in WORD.findall(PARENTHESES.sub(" ", text))]
    if len(words) > 1 and words[0] in LEADING[lang]:
        words = words[1:]
    return max(1, len(words))


def gloss_cost(text: str, lang: str, sense: int, position: int, rank: int) -> int:
    words = min(word_count(text, lang) - 1, MAX_STEPS)
    aside = min(sum(len(WORD.findall(p)) for p in PARENTHESES.findall(text)), MAX_STEPS)
    place = SENSE_COST * min(sense, MAX_STEPS) + GLOSS_COST * min(position, MAX_STEPS)
    return rank + WORDS_COST * words + ASIDE_COST * aside + place


def entry_glosses(entry_id: int, senses: list[list[tuple]], lang: str, rank: int) -> list[Gloss]:
    out = []
    for s, glosses in enumerate(senses):
        for g, (_, text) in enumerate(glosses):
            out.append(Gloss(gloss_cost(text, lang, s, g, rank), entry_id, len(out), text))
    return out
