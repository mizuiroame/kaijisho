# SPDX-License-Identifier: AGPL-3.0-or-later
"""The packed records of the database (varints and length-prefixed UTF-8), read by source/kd_entry.c."""

from collections.abc import Sequence

Gloss = tuple[str | None, str]
TagIds = dict[tuple[str, str], int]

GLOSS_TYPES = {None: 0, "lit": 1, "fig": 2, "expl": 3, "tm": 4}


class Packer:
    def __init__(self) -> None:
        self.parts = bytearray()

    def num(self, value: int) -> None:
        if value < 0:
            raise ValueError("negative number")
        while value >= 0x80:
            self.parts.append(value & 0x7F | 0x80)
            value >>= 7
        self.parts.append(value)

    def signed(self, value: int) -> None:
        self.num(value << 1 if value >= 0 else (-value << 1) - 1)

    def text(self, value: str) -> None:
        raw = value.encode("utf-8")
        if b"\0" in raw:
            raise ValueError("NUL in text")
        self.num(len(raw))
        self.parts += raw

    def nums(self, values: Sequence[int]) -> None:
        self.num(len(values))
        for value in values:
            self.num(value)

    def texts(self, values: Sequence[str]) -> None:
        self.num(len(values))
        for value in values:
            self.text(value)

    def getvalue(self) -> bytes:
        return bytes(self.parts)


def pack_glosses(p: Packer, glosses: list[Gloss]) -> None:
    p.num(len(glosses))
    for kind, text in glosses:
        p.num(GLOSS_TYPES[kind])
        p.text(text)


def _pack_sense(p: Packer, sense: dict, tag_id: TagIds) -> None:
    for kind in ("pos", "field", "misc", "dial"):
        p.nums([tag_id[kind, code] for code in sense[kind]])
    p.nums(sense["stagk"])
    p.nums(sense["stagr"])
    p.texts(sense["info"])
    p.texts(sense["xref"])
    p.texts(sense["ant"])
    p.num(len(sense["lsource"]))
    for lang, wasei, part, text in sense["lsource"]:
        p.text(lang)
        p.num(wasei | part << 1)
        p.text(text)
    pack_glosses(p, sense["gloss"])


def pack_entry(entry: dict, tag_id: TagIds, jlpt: int) -> bytes:
    p = Packer()
    p.num(len(entry["kanji"]))
    for k in entry["kanji"]:
        p.text(k["text"])
        p.num(int(k["common"]))
        p.nums([tag_id["kinf", code] for code in k["inf"]])
    p.num(len(entry["kana"]))
    for r in entry["kana"]:
        p.text(r["text"])
        p.num(int(r["common"]) | int(r["nokanji"]) << 1)
        p.nums(r["restr"])
        p.nums([tag_id["rinf", code] for code in r["inf"]])
    p.num(len(entry["senses"]))
    for sense in entry["senses"]:
        _pack_sense(p, sense, tag_id)
    p.num(jlpt)
    return p.getvalue()


def pack_spanish(senses: list[list[Gloss]]) -> bytes:
    """Only glosses: the Spanish senses aren't aligned with the English ones."""
    p = Packer()
    p.num(len(senses))
    for glosses in senses:
        pack_glosses(p, glosses)
    return p.getvalue()
