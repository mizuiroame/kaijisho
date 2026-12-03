# SPDX-License-Identifier: AGPL-3.0-or-later
"""Reads EDRDG's JMnedict XML (proper names; untrusted data) into plain dictionaries, entry by entry."""
import gzip
import re
import xml.etree.ElementTree as ET
from collections.abc import Iterator
from pathlib import Path

from . import DataError
from .jmdict import ENTITY, FEED_CHARS, REFERENCE, XML_ENTITIES, split_document

KNOWN = {
    "entry": {"ent_seq", "k_ele", "r_ele", "trans"},
    "k_ele": {"keb", "ke_inf", "ke_pri"},
    "r_ele": {"reb", "re_restr", "re_inf", "re_pri"},
    "trans": {"name_type", "xref", "trans_det"},
}
XML_LANG = "{http://www.w3.org/XML/1998/namespace}lang"
TYPES_MAX = 31  # A bit each in the database's types.


def read_types(doctype: str) -> list[tuple[str, str]]:
    """[(code, name)] of the DTD's name types, in its order."""
    types = [(m[1], m[2]) for m in ENTITY.finditer(doctype)]
    if not types or len(types) > TYPES_MAX:
        raise DataError(f"{len(types)} name types in the DTD")
    return types


def _check_children(element: ET.Element) -> None:
    for child in element:
        if child.tag not in KNOWN[element.tag]:
            raise DataError(f"unknown element <{child.tag}> in <{element.tag}>")


def parse_entry(element: ET.Element) -> dict:
    _check_children(element)
    for part in element.findall("k_ele") + element.findall("r_ele"):
        _check_children(part)
    kanji = [k.findtext("keb") for k in element.findall("k_ele")]
    kana = [r.findtext("reb") for r in element.findall("r_ele")]
    types, trans = [], []
    for t in element.findall("trans"):
        _check_children(t)
        types += [n.text for n in t.findall("name_type") if n.text not in types]
        trans += [d.text for d in t.findall("trans_det") if d.get(XML_LANG, "eng") == "eng" and d.text
                  and d.text not in trans]
    if not kana:
        raise DataError(f"a name without a reading: {element.findtext('ent_seq')}")
    # JMnedict marks a few thousand well-known names (all "spec1") with a priority.
    marked = any(part.find(tag) is not None for part, tag in [(k, "ke_pri") for k in element.findall("k_ele")]
                 + [(r, "re_pri") for r in element.findall("r_ele")])
    return {"id": int(element.findtext("ent_seq")), "kanji": kanji, "kana": kana, "types": types, "trans": trans,
            "marked": marked}


class Jmnedict:
    def __init__(self, path: Path) -> None:
        with gzip.open(path, "rt", encoding="utf-8") as f:
            text = f.read()
        if "<JMnedict>" not in text:
            raise DataError("no <JMnedict> root")
        created = re.search(r"JMnedict created: (\d{4}-\d\d-\d\d)", text)
        if not created:
            raise DataError("no creation date")
        self.date = created[1]
        doctype, body = split_document(text)
        self.types = read_types(doctype)
        codes = {code for code, _ in self.types}

        def code(match: re.Match) -> str:
            if match[1] in XML_ENTITIES:
                return match[0]
            if match[1] not in codes:
                raise DataError(f"unknown entity &{match[1]};")
            return match[1]

        self._body = REFERENCE.sub(code, body)

    def entries(self) -> Iterator[dict]:
        parser = ET.XMLPullParser(["end"])
        for start in range(0, len(self._body), FEED_CHARS):
            parser.feed(self._body[start:start + FEED_CHARS])
            for _, element in parser.read_events():
                if element.tag == "entry":
                    yield parse_entry(element)
                    element.clear()
        parser.close()
