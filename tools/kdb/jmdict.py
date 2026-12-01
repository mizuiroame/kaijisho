# SPDX-License-Identifier: AGPL-3.0-or-later
"""Reads EDRDG's JMdict XML (untrusted data) into plain dictionaries, entry by entry."""
import gzip
import re
import xml.etree.ElementTree as ET
from collections.abc import Iterator
from pathlib import Path

from . import DataError

ENTITY = re.compile(r'<!ENTITY (\S+) "([^"]*)">')
SECTION = re.compile(r"<!-- <([\w_]+)>.* entities -->")
REFERENCE = re.compile(r"&([\w-]+);")
XML_ENTITIES = {"amp", "lt", "gt", "quot", "apos"}
SECTION_KIND = {"dial": "dial", "field": "field", "ke_inf": "kinf", "misc": "misc", "pos": "pos", "re_inf": "rinf"}
PRIORITY = re.compile(r"(news|ichi|spec|gai)[12]$|nf\d\d$")
COMMON = {"news1", "ichi1", "spec1", "spec2", "gai1"}
XML_LANG = "{http://www.w3.org/XML/1998/namespace}lang"
KNOWN = {
    "entry": {"ent_seq", "k_ele", "r_ele", "sense"},
    "k_ele": {"keb", "ke_inf", "ke_pri"},
    "r_ele": {"reb", "re_nokanji", "re_restr", "re_inf", "re_pri"},
    "sense": {"stagk", "stagr", "pos", "xref", "ant", "field", "misc", "s_inf", "lsource", "dial", "gloss", "example"},
}
GLOSS_TYPES = {None, "lit", "fig", "expl", "tm"}
FEED_CHARS = 1 << 18


def split_document(text: str) -> tuple[str, str]:
    """(doctype, body): the DOCTYPE is never given to the XML parser."""
    start = text.index("<!DOCTYPE")
    end = text.index("]>", start) + 2
    return text[start:end], text[end:]


def read_tags(doctype: str) -> list[tuple[str, str, str]]:
    """[(kind, code, name)] of the DTD's entities, by the section comment they follow."""
    tags, kind = [], None
    for line in doctype.splitlines():
        section = SECTION.search(line)
        if section:
            kind = SECTION_KIND.get(section[1])
            if not kind:
                raise DataError(f"unknown entity section: {section[1]}")
        entity = ENTITY.search(line)
        if entity:
            if not kind:
                raise DataError(f"entity outside a section: {entity[1]}")
            tags.append((kind, entity[1], entity[2]))
    if not tags:
        raise DataError("no entities in the DTD (another format, as JMdict NG?)")
    return tags


def _codes_for_references(body: str, codes: set[str]) -> str:
    def code(match: re.Match) -> str:
        name = match[1]
        if name in XML_ENTITIES:
            return match[0]
        if name not in codes:
            raise DataError(f"unknown entity &{name};")
        return name

    return REFERENCE.sub(code, body)


def _check_children(element: ET.Element) -> None:
    for child in element:
        if child.tag not in KNOWN[element.tag]:
            raise DataError(f"unknown element <{child.tag}> in <{element.tag}>")


def _priorities(element: ET.Element, name: str) -> list[str]:
    marks = [p.text for p in element.findall(name)]
    for mark in marks:
        if not PRIORITY.match(mark):
            raise DataError(f"unknown priority mark: {mark}")
    return marks


def _form(element: ET.Element, text_name: str, inf_name: str, pri_name: str) -> dict:
    _check_children(element)
    marks = _priorities(element, pri_name)
    return {
        "text": element.findtext(text_name),
        "inf": [i.text for i in element.findall(inf_name)],
        "pri": marks,
        "common": bool(COMMON & set(marks)),
    }


def _readings(entry: ET.Element, kanji: list[str]) -> list[dict]:
    out = []
    for element in entry.findall("r_ele"):
        form = _form(element, "reb", "re_inf", "re_pri")
        restr = [kanji.index(r.text) for r in element.findall("re_restr")]
        out.append({**form, "nokanji": element.find("re_nokanji") is not None, "restr": restr})
    return out


def _lsource(element: ET.Element) -> tuple[str, bool, bool, str]:
    return (element.get(XML_LANG, "eng"), element.get("ls_wasei") == "y", element.get("ls_type") == "part",
            element.text or "")


def _glosses(sense: ET.Element, lang: str) -> list[tuple[str | None, str]]:
    out = []
    for gloss in sense.findall("gloss"):
        text = "".join(gloss.itertext())
        if gloss.get(XML_LANG, "eng") != lang or not text.strip():
            continue
        kind = gloss.get("g_type")
        if kind not in GLOSS_TYPES:
            raise DataError(f"unknown gloss type: {kind}")
        out.append((kind, text))
    return out


def _example(element: ET.Element) -> dict:
    source = element.find("ex_srce")
    if source.get("exsrc_type") != "tat":
        raise DataError(f"unknown example source: {source.get('exsrc_type')}")
    sentences = {s.get(XML_LANG, "eng"): s.text for s in element.findall("ex_sent")}
    return {"id": int(source.text), "word": element.findtext("ex_text"), "sentences": sentences}


def _sense(element: ET.Element, kanji: list[str], kana: list[str], pos: list[str], lang: str) -> dict:
    def texts(name: str) -> list[str]:
        return [e.text for e in element.findall(name)]

    return {
        "pos": pos,
        "field": texts("field"), "misc": texts("misc"), "dial": texts("dial"),
        "stagk": [kanji.index(k) for k in texts("stagk")],
        "stagr": [kana.index(r) for r in texts("stagr")],
        "info": texts("s_inf"), "xref": texts("xref"), "ant": texts("ant"),
        "lsource": [_lsource(e) for e in element.findall("lsource")],
        "gloss": _glosses(element, lang),
        "examples": [_example(e) for e in element.findall("example")],
    }


def parse_entry(element: ET.Element, lang: str = "eng") -> dict:
    _check_children(element)
    kanji = [_form(k, "keb", "ke_inf", "ke_pri") for k in element.findall("k_ele")]
    kanji_texts = [k["text"] for k in kanji]
    kana = _readings(element, kanji_texts)
    senses, pos = [], []
    for sense in element.findall("sense"):
        _check_children(sense)
        pos = [p.text for p in sense.findall("pos")] or pos  # A sense without its own has the earlier one's.
        senses.append(_sense(sense, kanji_texts, [r["text"] for r in kana], pos, lang))
    return {"id": int(element.findtext("ent_seq")), "kanji": kanji, "kana": kana, "senses": senses}


class Jmdict:
    def __init__(self, path: Path) -> None:
        with gzip.open(path, "rt", encoding="utf-8") as f:
            text = f.read()
        if "<JMdict>" not in text:
            raise DataError("no <JMdict> root (JMdict NG isn't supported yet)")
        created = re.search(r"JMdict created: (\d{4}-\d\d-\d\d)", text)
        if not created:
            raise DataError("no creation date")
        self.date = created[1]
        doctype, body = split_document(text)
        self.tags = read_tags(doctype)
        self._body = _codes_for_references(body, {code for _, code, _ in self.tags})

    def entries(self, lang: str = "eng") -> Iterator[dict]:
        parser = ET.XMLPullParser(["end"])
        for start in range(0, len(self._body), FEED_CHARS):
            parser.feed(self._body[start:start + FEED_CHARS])
            for _, element in parser.read_events():
                if element.tag == "entry":
                    yield parse_entry(element, lang)
                    element.clear()
        parser.close()
