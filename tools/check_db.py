#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Compares a built core database with the XML it came from, sharing no code with the converter:

    python3 -I tools/check_db.py data/dl data/out/kd-core-DATE.db

Every entry, form, gloss, kanji and stroke; and the English index for a sample of words."""
import gzip
import random
import re
import sqlite3
import sys
import unicodedata
import xml.parsers.expat
from collections import defaultdict
from pathlib import Path

import zstandard

SAMPLE_WORDS = 3000
COMMON = {"news1", "ichi1", "spec1", "spec2", "gai1"}
GLOSS_KINDS = ["", "lit", "fig", "expl", "tm"]
KANA = {chr(c): chr(c - 96) for c in [*range(0x30A1, 0x30F7), 0x30FD, 0x30FE]}
LONG = {}
for _vowel, _row in (("あ", "ぁあかがゕさざただなはばぱまゃやらゎわ"), ("い", "ぃいきぎしじちぢにひびぴみりゐ"),
                     ("う", "ぅうくぐすずっつづぬふぶぷむゅゆるゔ"), ("え", "ぇえけげゖせぜてでねへべぺめれゑ"),
                     ("お", "ぉおこごそぞとどのほぼぽもょよろを")):
    LONG.update({k: _vowel for k in _row})


class Failures:
    def __init__(self) -> None:
        self.count = 0
        self.checks = 0

    def check(self, good: bool, *what: object) -> None:
        self.checks += 1
        if not good:
            self.count += 1
            if self.count <= 30:
                sys.stderr.write("DIFFERENT: " + " ".join(map(str, what)) + "\n")


class Node:
    def __init__(self, tag: str, attrs: dict[str, str]) -> None:
        self.tag, self.attrs, self.children, self.text = tag, attrs, [], ""

    def all(self, tag: str) -> list["Node"]:
        return [c for c in self.children if c.tag == tag]

    def texts(self, tag: str) -> list[str]:
        return [c.text for c in self.all(tag)]


def walk(path: Path, wanted: str, visit: object) -> None:
    """Calls visit(Node) for each element named wanted, with expat's own reading of the DTD's entities."""
    stack: list[Node] = []

    def start(tag: str, attrs: dict[str, str]) -> None:
        if stack or tag == wanted:
            stack.append(Node(tag, attrs))

    def end(tag: str) -> None:
        if not stack:
            return
        node = stack.pop()
        if stack:
            stack[-1].children.append(node)
        else:
            visit(node)

    def data(text: str) -> None:
        if stack:
            stack[-1].text += text

    parser = xml.parsers.expat.ParserCreate()
    parser.StartElementHandler, parser.EndElementHandler, parser.CharacterDataHandler = start, end, data
    with gzip.open(path) as f:
        parser.ParseFile(f)


def key(text: str) -> str:
    folded = unicodedata.normalize("NFKC", text).replace("〜", "~")
    folded = "".join(KANA.get(c, c.lower() if c.isascii() else c) for c in re.sub(r"[ \t\n\r・]", "", folded))
    out = ""
    for c in folded:
        out += LONG.get(out[-1:], c) if c == "ー" else c
    return out or unicodedata.normalize("NFKC", text)


class Reader:
    def __init__(self, raw: bytes) -> None:
        self.raw, self.at = raw, 0

    def num(self) -> int:
        value = shift = 0
        while True:
            byte = self.raw[self.at]
            self.at += 1
            value |= (byte & 127) << shift
            shift += 7
            if byte < 128:
                return value

    def signed(self) -> int:
        n = self.num()
        return -((n + 1) // 2) if n & 1 else n // 2

    def text(self) -> str:
        size = self.num()
        self.at += size
        return self.raw[self.at - size:self.at].decode("utf-8")

    def nums(self) -> list[int]:
        return [self.num() for _ in range(self.num())]

    def texts(self) -> list[str]:
        return [self.text() for _ in range(self.num())]


class Bodies:
    def __init__(self, db: sqlite3.Connection, name: str) -> None:
        raw = db.execute("SELECT value FROM meta WHERE key=?", (f"zdict_{name}",)).fetchone()[0]
        self.unpack = zstandard.ZstdDecompressor(dict_data=zstandard.ZstdCompressionDict(raw) if raw else None)

    def read(self, blob: bytes) -> Reader:
        return Reader(self.unpack.decompress(blob))


def sense_of_xml(sense: Node, pos: list[str], kanji: list[str], kana: list[str]) -> tuple:
    lsource = [(n.attrs.get("xml:lang", "eng"), n.attrs.get("ls_wasei") == "y", n.attrs.get("ls_type") == "part",
                n.text) for n in sense.all("lsource")]
    gloss = [(n.attrs.get("g_type", ""), n.text) for n in sense.all("gloss")]
    return (pos, sense.texts("field"), sense.texts("misc"), sense.texts("dial"),
            [kanji.index(t) for t in sense.texts("stagk")], [kana.index(t) for t in sense.texts("stagr")],
            sense.texts("s_inf"), sense.texts("xref"), sense.texts("ant"), lsource, gloss)


def entry_of_xml(node: Node) -> tuple:
    kanji = [(k.texts("keb")[0], bool(COMMON & set(k.texts("ke_pri"))), k.texts("ke_inf")) for k in node.all("k_ele")]
    kebs = [k[0] for k in kanji]
    kana = [(r.texts("reb")[0], bool(COMMON & set(r.texts("re_pri"))), bool(r.all("re_nokanji")),
             [kebs.index(t) for t in r.texts("re_restr")], r.texts("re_inf")) for r in node.all("r_ele")]
    senses, pos = [], []
    for sense in node.all("sense"):
        pos = sense.texts("pos") or pos
        senses.append(sense_of_xml(sense, pos, kebs, [r[0] for r in kana]))
    return kanji, kana, senses


def entry_of_db(r: Reader, names: dict[int, str]) -> tuple:
    def tags() -> list[str]:
        return [names[i] for i in r.nums()]

    kanji = [(r.text(), bool(r.num()), tags()) for _ in range(r.num())]
    kana = []
    for _ in range(r.num()):
        text, flags = r.text(), r.num()
        kana.append((text, bool(flags & 1), bool(flags & 2), r.nums(), tags()))
    senses = []
    for _ in range(r.num()):
        head = [tags(), tags(), tags(), tags(), r.nums(), r.nums(), r.texts(), r.texts(), r.texts()]
        lsource = []
        for _ in range(r.num()):
            lang, flags = r.text(), r.num()
            lsource.append((lang, bool(flags & 1), bool(flags & 2), r.text()))
        gloss = []
        for _ in range(r.num()):
            kind = GLOSS_KINDS[r.num()]
            gloss.append((kind, r.text()))
        senses.append((*head, lsource, gloss))
    return kanji, kana, senses


def check_words(db: sqlite3.Connection, path: Path, fails: Failures) -> None:
    bodies = Bodies(db, "entry")
    names = dict(db.execute("SELECT id, name FROM tag"))
    stored = dict(db.execute("SELECT id, body FROM entry"))
    forms: dict[str, set] = defaultdict(set)
    words: dict[str, set] = defaultdict(set)
    total = len(stored)

    def visit(node: Node) -> None:
        number = int(node.texts("ent_seq")[0])
        expected = entry_of_xml(node)
        blob = stored.pop(number, None)
        fails.check(blob is not None, "missing entry", number)
        if blob is not None:
            r = bodies.read(blob)
            got = entry_of_db(r, names)
            fails.check(got == expected and r.at == len(r.raw), "entry", number, got, expected)
        for kind, texts in enumerate((expected[0], expected[1])):
            for form in texts:
                forms[key(form[0])].add((number, kind))
        for sense in expected[2]:
            for _, gloss in sense[10]:
                for word in tokens(gloss):
                    words[word].add(number)

    walk(path, "entry", visit)
    fails.check(not stored, "extra entries", list(stored)[:5])
    check_forms(db, forms, fails)
    check_index(db, words, fails)
    print(f"entries {total}, keys {len(forms)}, English words {len(words)} (sample {SAMPLE_WORDS})")


def check_forms(db: sqlite3.Connection, forms: dict[str, set], fails: Failures) -> None:
    got: dict[str, set] = defaultdict(set)
    for norm, entry, kind in db.execute("SELECT norm, entry, kind FROM form"):
        got[norm].add((entry, kind))
    for norm in forms.keys() | got.keys():
        fails.check(forms.get(norm) == got.get(norm), "form", norm, forms.get(norm), got.get(norm))


def tokens(text: str) -> list[str]:
    """unicode61's: letters and digits, without case nor diacritics."""
    plain = "".join(c for c in unicodedata.normalize("NFD", text.lower()) if not unicodedata.combining(c))
    return re.findall(r"[^\W_]+", plain)


def check_index(db: sqlite3.Connection, words: dict[str, set], fails: Failures) -> None:
    ascii_words = sorted(w for w in words if w.isascii())
    sample = random.Random(1).sample(ascii_words, SAMPLE_WORDS - 4) + ["to", "eat", "water", "the"]
    for word in sample:
        found = {row[0] for row in db.execute("SELECT r.entry FROM gloss_en f JOIN gloss_en_ref r ON r.id = f.rowid "
                                              "WHERE gloss_en MATCH ?", (f'"{word}"',))}
        fails.check(found == words[word], "index", word, len(found), len(words[word]))


def check_kanji(db: sqlite3.Connection, path: Path, fails: Failures) -> None:
    bodies = Bodies(db, "kanji")
    stored = dict(db.execute("SELECT cp, body FROM kanji"))
    total = len(stored)

    def number(misc: Node, name: str) -> int:
        return int((misc.texts(name) or ["0"])[0])

    def visit(node: Node) -> None:
        char, misc = node.texts("literal")[0], node.all("misc")[0]
        groups = [g for rm in node.all("reading_meaning") for g in rm.all("rmgroup")]
        radical = [int(r.text) for r in node.all("radical")[0].children if r.attrs["rad_type"] == "classical"]
        expected = ([number(misc, n) for n in ("grade", "stroke_count", "freq", "jlpt")] + radical[:1],
                    [r.text for g in groups for r in g.all("reading") if r.attrs["r_type"] == "ja_on"],
                    [r.text for g in groups for r in g.all("reading") if r.attrs["r_type"] == "ja_kun"],
                    [n for rm in node.all("reading_meaning") for n in rm.texts("nanori")],
                    [m.text for g in groups for m in g.all("meaning") if "m_lang" not in m.attrs])
        r = bodies.read(stored.pop(ord(char)))
        got = ([r.num() for _ in range(5)], r.texts(), r.texts(), r.texts(), r.texts())
        fails.check(got == expected, "kanji", char, got, expected)

    walk(path, "character", visit)
    fails.check(not stored, "extra kanji")
    print(f"kanji {total}")


def check_components(db: sqlite3.Connection, fails: Failures) -> None:
    """RADKFILEX (the component table) and KRADFILE+2 (the kanji's own list) must agree with each other."""
    bodies = Bodies(db, "kanji")
    members = {part: set(chars) for part, chars in db.execute("SELECT part, members FROM component")}
    listed: dict[str, set] = defaultdict(set)
    for cp, blob in db.execute("SELECT cp, body FROM kanji"):
        r = bodies.read(blob)
        _ = [r.num() for _ in range(5)], r.texts(), r.texts(), r.texts(), r.texts()
        for part in r.text():
            listed[part].add(chr(cp))
    unknown = set(listed) - set(members)
    differ = {p: (len(members[p] - listed[p]), len(listed[p] - members[p])) for p in members
              if members[p] != listed[p]}
    fails.check(not unknown, "components without members", unknown)
    print(f"components {len(members)}, with a different list in KRADFILE: {len(differ)} "
          f"({sum(a for a, _ in differ.values())} only in RADKFILEX, {sum(b for _, b in differ.values())} only there)")


def svg_points(d: str) -> list[tuple[float, float]]:
    """Every point of a path (control points too), read with floats."""
    out, at, control, start = [], (0.0, 0.0), (0.0, 0.0), True
    for command, rest in re.findall(r"([MmCcSs])([^MmCcSs]*)", d):
        values = [float(v) for v in re.findall(r"[-+]?(?:\d+\.?\d*|\.\d+)", rest)]
        size = {"m": 2, "c": 6, "s": 4}[command.lower()]
        for i in range(0, len(values), size):
            base = at if command.islower() else (0.0, 0.0)
            pts = [(base[0] + values[j], base[1] + values[j + 1]) for j in range(i, i + size, 2)]
            if command.lower() == "s":
                pts = [(2 * at[0] - control[0], 2 * at[1] - control[1])] + pts
            out += pts
            at, control = pts[-1], pts[-1] if start else pts[-2]
            start = False
    return out


def check_strokes(db: sqlite3.Connection, path: Path, fails: Failures) -> None:
    bodies = Bodies(db, "strokes")
    stored = dict(db.execute("SELECT cp, body FROM strokes"))
    total, worst = len(stored), 0.0

    def visit(node: Node) -> None:
        nonlocal worst
        paths: list[str] = []

        def collect(n: Node) -> None:
            if n.tag == "path":
                paths.append(n.attrs["d"])
            for child in n.children:
                collect(child)

        collect(node)
        char = int(node.attrs["id"].split("_")[1], 16)
        r = bodies.read(stored.pop(char))
        fails.check(r.num() == len(paths), "strokes", hex(char))
        x = y = 0
        for d in paths:
            expected = svg_points(d)
            count = r.num() * 3 + 1
            fails.check(count == len(expected), "points", hex(char), count, len(expected))
            for ex, ey in expected[:count]:
                x, y = x + r.signed(), y + r.signed()
                worst = max(worst, abs(x / 100 - ex), abs(y / 100 - ey))
        fails.check(r.at == len(r.raw), "strokes end", hex(char))

    walk(path, "kanji", visit)
    fails.check(not stored and worst < 0.0051, "strokes error", worst)
    print(f"stroke drawings {total}, biggest difference {worst:.5f} of 109")


def main() -> int:
    sources, path = Path(sys.argv[1]), Path(sys.argv[2])
    db = sqlite3.connect(f"file:{path}?mode=ro&immutable=1", uri=True)
    fails = Failures()
    check_words(db, sources / "JMdict_e/JMdict_e.gz", fails)
    check_kanji(db, sources / "kanjidic2/kanjidic2.xml.gz", fails)
    check_components(db, fails)
    check_strokes(db, sources / "kanjivg/kanjivg.xml.gz", fails)
    print(f"{fails.checks} checks, {fails.count} differences")
    return 1 if fails.count else 0


if __name__ == "__main__":
    sys.exit(main())
