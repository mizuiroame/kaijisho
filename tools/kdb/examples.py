# SPDX-License-Identifier: AGPL-3.0-or-later
"""Example sentences: which word has which comes from JMdict_e_examp; text and author, from Tatoeba.

CC BY asks for the author of each sentence, so one whose author can't be found is left out."""
import bz2
from collections import Counter, defaultdict
from collections.abc import Iterable
from pathlib import Path
from typing import NamedTuple

from . import DataError

NO_USER = "\\N"


class Sentence(NamedTuple):
    id: int
    text: str
    author: str  # "" when the sentence has no owner on Tatoeba.


class Corpus(NamedTuple):
    japanese: dict[int, Sentence]
    english: dict[int, Sentence]
    spanish: dict[int, Sentence]
    to_english: dict[int, list[int]]
    to_spanish: dict[int, list[int]]


def read_sentences(path: Path, wanted: set[int]) -> dict[int, Sentence]:
    out = {}
    with bz2.open(path, "rt", encoding="utf-8", newline="\n") as f:
        for line in f:
            fields = line.rstrip("\n").split("\t")
            if len(fields) != 6:
                raise DataError(f"{path.name}: {len(fields)} fields in a line")
            if int(fields[0]) in wanted:
                author = "" if fields[3] == NO_USER else fields[3]
                out[int(fields[0])] = Sentence(int(fields[0]), fields[2], author)
    return out


def read_links(path: Path, wanted: set[int]) -> dict[int, list[int]]:
    links = defaultdict(list)
    with bz2.open(path, "rt", encoding="utf-8") as f:
        for line in f:
            source, target = map(int, line.split("\t"))
            if source in wanted:
                links[source].append(target)
    return {source: sorted(targets) for source, targets in links.items()}


def read_corpus(folder: Path, wanted: set[int]) -> Corpus:
    to_english = read_links(folder / "tatoeba_jpn_eng/jpn-eng_links.tsv.bz2", wanted)
    to_spanish = read_links(folder / "tatoeba_jpn_spa/jpn-spa_links.tsv.bz2", wanted)
    return Corpus(
        read_sentences(folder / "tatoeba_jpn/jpn_sentences_detailed.tsv.bz2", wanted),
        read_sentences(folder / "tatoeba_eng/eng_sentences_detailed.tsv.bz2", set().union(*to_english.values())),
        read_sentences(folder / "tatoeba_spa/spa_sentences_detailed.tsv.bz2", set().union(*to_spanish.values())),
        to_english, to_spanish)


def _with_author(ids: Iterable[int], sentences: dict[int, Sentence]) -> list[Sentence]:
    return [sentences[i] for i in ids if i in sentences and sentences[i].author]


def _pick(candidates: list[Sentence], text: str) -> Sentence | None:
    """The one with JMdict's own text, else the oldest on Tatoeba."""
    same = [s for s in candidates if s.text == text]
    return (same or candidates or [None])[0]


def resolve(example: dict, corpus: Corpus, stats: Counter) -> tuple[Sentence, Sentence | None, Sentence | None] | None:
    """(Japanese, English, Spanish), or None when the sentence can't be used."""
    japanese = corpus.japanese.get(example["id"])
    if not japanese or not japanese.author:
        stats["sentence gone from Tatoeba" if not japanese else "sentence without author"] += 1
        return None
    if example["word"] not in japanese.text:
        stats["word not in the sentence"] += 1
        return None
    if japanese.text != example["sentences"].get("jpn"):
        stats["Japanese text changed (Tatoeba's is used)"] += 1
    wanted = example["sentences"].get("eng", "")
    english = _pick(_with_author(corpus.to_english.get(japanese.id, []), corpus.english), wanted)
    spanish = _pick(_with_author(corpus.to_spanish.get(japanese.id, []), corpus.spanish), "")
    stats["English same as JMdict's" if english and english.text == wanted else
          "another English translation" if english else "no English with author"] += 1
    stats["with Spanish"] += spanish is not None
    return japanese, english, spanish
