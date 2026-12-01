# SPDX-License-Identifier: AGPL-3.0-or-later
"""Kanji: KANJIDIC2 (without the third parties' codes), RADKFILE/KRADFILE and KanjiVG's strokes."""
import gzip
import re
import xml.etree.ElementTree as ET
import zipfile
from collections.abc import Iterator
from pathlib import Path

from . import DataError
from .codec import Packer
from .norm import normalize

READING_ON, READING_KUN, READING_STEM, READING_NAME = range(4)
MAX_ZIP_MEMBER = 4 << 20
# RADKFILE names some components by a kanji that has them; these are the components themselves.
COMPONENT_SHAPES = {
    "化": "⺅", "个": "𠆢", "并": "丷", "刈": "⺉", "込": "⻌", "尚": "⺌", "忙": "⺖", "扎": "⺘", "汁": "⺡", "犯": "⺨",
    "艾": "⺾", "邦": "⻏", "阡": "⻖", "老": "⺹", "杰": "⺣", "礼": "⺭", "疔": "⽧", "禹": "⽱", "初": "⻂", "買": "⺲",
    "滴": "啇",
}


class Kanjidic:
    def __init__(self, path: Path) -> None:
        with gzip.open(path, "rt", encoding="utf-8") as f:
            text = f.read()
        self.date = re.search(r"<date_of_creation>(\d{4}-\d\d-\d\d)", text)[1]
        end = text.index("]>") + 2  # The DOCTYPE is never given to the parser.
        if "<kanjidic2>" not in text[end:end + 200]:
            raise DataError("no <kanjidic2> root")
        self._body = text[end:]

    def characters(self) -> Iterator[dict]:
        parser = ET.XMLPullParser(["end"])
        parser.feed(self._body)
        parser.close()
        for _, element in parser.read_events():
            if element.tag == "character":
                yield _character(element)
                element.clear()


def _number(misc: ET.Element, name: str) -> int:
    text = misc.findtext(name)
    return int(text) if text else 0


def _character(element: ET.Element) -> dict:
    misc = element.find("misc")
    radical = [r.text for r in element.iter("rad_value") if r.get("rad_type") == "classical"]
    readings = {"ja_on": [], "ja_kun": []}
    for r in element.iter("reading"):
        if r.get("r_type") in readings:
            readings[r.get("r_type")].append(r.text)
    meanings = {"en": [], "es": []}
    for m in element.iter("meaning"):
        if m.get("m_lang", "en") in meanings:
            meanings[m.get("m_lang", "en")].append(m.text)
    return {
        "char": element.findtext("literal"),
        "grade": _number(misc, "grade"), "strokes": _number(misc, "stroke_count"),
        "freq": _number(misc, "freq"), "jlpt": _number(misc, "jlpt"), "radical": int(radical[0]),
        "on": readings["ja_on"], "kun": readings["ja_kun"],
        "names": [n.text for n in element.iter("nanori")], "meanings": meanings,
    }


def pack_kanji(kanji: dict, parts: str, jlpt: int) -> bytes:
    p = Packer()
    for name in ("grade", "strokes", "freq", "jlpt", "radical"):
        p.num(kanji[name])
    for values in (kanji["on"], kanji["kun"], kanji["names"], kanji["meanings"]["en"]):
        p.texts(values)
    p.text(parts)
    p.num(jlpt)
    return p.getvalue()


def reading_keys(kanji: dict) -> set[tuple[str, int]]:
    """(key, kind): a kun reading く.う is found as くう and as its stem く."""
    keys = {(normalize(on.replace("-", "")), READING_ON) for on in kanji["on"]}
    for kun in kanji["kun"]:
        bare = kun.replace("-", "")
        keys.add((normalize(bare.replace(".", "")), READING_KUN))
        if "." in bare:
            keys.add((normalize(bare.split(".")[0]), READING_STEM))
    return keys | {(normalize(name), READING_NAME) for name in kanji["names"]}


def _zip_text(archive: zipfile.ZipFile, name: str) -> str:
    if archive.getinfo(name).file_size > MAX_ZIP_MEMBER:
        raise DataError(f"{name} is too big")
    return archive.read(name).decode("euc_jp")


def read_parts(path: Path) -> dict[str, str]:
    """kanji -> its components, of KRADFILE and KRADFILE2."""
    parts: dict[str, str] = {}
    with zipfile.ZipFile(path) as archive:
        for name in ("kradfile", "kradfile2"):
            for line in _zip_text(archive, name).splitlines():
                if line.startswith("#") or " : " not in line:
                    continue
                char, listed = line.split(" : ")
                parts[char.strip()] = "".join(dict.fromkeys(listed.split()))
    return parts


def read_components(path: Path) -> list[dict]:
    """[{part, strokes, members}] of RADKFILEX, in its order (by strokes)."""
    out: list[dict] = []
    with zipfile.ZipFile(path) as archive:
        for line in _zip_text(archive, "radkfilex").splitlines():
            if line.startswith("#") or not line:
                continue
            if line.startswith("$"):
                fields = line.split()
                out.append({"part": fields[1], "strokes": int(fields[2]), "members": ""})
            else:
                out[-1]["members"] += line.strip()
    for component in out:
        component["members"] = "".join(sorted(set(component["members"])))
        component["shape"] = COMPONENT_SHAPES.get(component["part"], component["part"])
    return out
