# SPDX-License-Identifier: AGPL-3.0-or-later
"""The packages: core (words and kanji), examples, proper names, and Spanish (kept apart, not published)."""
import re
from collections import Counter
from collections.abc import Callable
from pathlib import Path

from . import codec, examples, gloss, jlpt, kanji, name_rank, rank, strokes
from .database import GLOSS_FTS, Compressor, Database
from .jmdict import Jmdict
from .names import Jmnedict
from .norm import normalize

KIND_KANJI, KIND_KANA = 0, 1
FLAG_COMMON, FLAG_SEARCH_ONLY, FLAG_IRREGULAR, FLAG_KATAKANA = 1, 2, 4, 1024
# The conjugation classes a form is checked with (KD_CLASS_* in source/kd_rules.h).
CLASS_BITS = {"v1": 8, "v5": 16, "vk": 32, "vs": 64, "vz": 128, "adj-i": 256, "suru-noun": 512}
CLASS_OF_POS = {"v1": "v1", "v1-s": "v1", "vk": "vk", "vs-i": "vs", "vs-s": "vs", "vz": "vz", "adj-i": "adj-i",
                "adj-ix": "adj-i", "aux-adj": "adj-i", "vs": "suru-noun"}
WORDS_PER_KANJI = 100
KATAKANA = re.compile("[ァ-ヺ]")
# Short prefixes with too many words to read them all on the console have their best ones listed.
PREFIX_LENGTHS = (1, 2, 3)
PREFIX_MANY = 400
PREFIX_KEPT = 100

CORE_SCHEMA = (
    "CREATE TABLE tag(id INTEGER PRIMARY KEY, kind TEXT, code TEXT, name TEXT)",
    "CREATE TABLE entry(id INTEGER PRIMARY KEY, rank INTEGER, body BLOB)",
    "CREATE TABLE form(norm TEXT, entry INTEGER, kind INTEGER, flags INTEGER, rank INTEGER, "
    "PRIMARY KEY(norm, entry, kind)) WITHOUT ROWID",
    "CREATE TABLE prefix_top(norm TEXT, place INTEGER, entry INTEGER, flags INTEGER, rank INTEGER, "
    "PRIMARY KEY(norm, place)) WITHOUT ROWID",
    GLOSS_FTS.format("gloss_en"),
    "CREATE TABLE kanji(cp INTEGER PRIMARY KEY, body BLOB)",
    "CREATE TABLE kanji_reading(norm TEXT, cp INTEGER, kind INTEGER, PRIMARY KEY(norm, cp, kind)) WITHOUT ROWID",
    "CREATE TABLE kanji_word(cp INTEGER, rank INTEGER, entry INTEGER, PRIMARY KEY(cp, rank, entry)) WITHOUT ROWID",
    "CREATE TABLE component(id INTEGER PRIMARY KEY, part TEXT, shape TEXT, strokes INTEGER, members TEXT)",
    "CREATE TABLE strokes(cp INTEGER PRIMARY KEY, body BLOB)",
)
EXAMPLES_SCHEMA = (
    "CREATE TABLE example(id INTEGER PRIMARY KEY, body BLOB)",
    "CREATE TABLE example_entry(entry INTEGER, sense INTEGER, example INTEGER, word TEXT, "
    "PRIMARY KEY(entry, sense, example)) WITHOUT ROWID",
    "CREATE TABLE translation(example INTEGER, lang TEXT, body BLOB, PRIMARY KEY(example, lang)) WITHOUT ROWID",
)
SPANISH_SCHEMA = (
    "CREATE TABLE entry(id INTEGER PRIMARY KEY, rank INTEGER, body BLOB)",
    GLOSS_FTS.format("gloss_es"),
    "CREATE TABLE kanji_es(cp INTEGER PRIMARY KEY, body BLOB)",
)
NAMES_SCHEMA = (
    "CREATE TABLE name_type(id INTEGER PRIMARY KEY, code TEXT, name TEXT)",
    "CREATE TABLE name(id INTEGER PRIMARY KEY, head TEXT, reading TEXT, types INTEGER, trans TEXT)",
    "CREATE TABLE name_form(norm TEXT, name INTEGER, PRIMARY KEY(norm, name)) WITHOUT ROWID",
)
# Names are numbered from here (never a JMdict word's number), in name_rank's order, which meta's name_order names.
NAME_FIRST = 5000000
NAME_ORDER = "used"
Log = Callable[[str, object], None]


def conjugation_bits(entry: dict) -> int:
    bits = 0
    for code in {code for sense in entry["senses"] for code in sense["pos"]}:
        name = CLASS_OF_POS.get(code) or ("v5" if code.startswith("v5") else None)
        bits |= CLASS_BITS[name] if name else 0
    return bits


def form_rows(entry: dict) -> list[tuple]:
    """(key, entry, kind, flags, rank), one per different key."""
    found: dict[tuple, tuple[int, int]] = {}
    classes = conjugation_bits(entry)
    for kind, forms in ((KIND_KANJI, entry["kanji"]), (KIND_KANA, entry["kana"])):
        for form in forms:
            flags = classes | (FLAG_COMMON if form["common"] else 0)
            flags |= FLAG_SEARCH_ONLY if rank.SEARCH_ONLY & set(form["inf"]) else 0
            flags |= FLAG_IRREGULAR if rank.IRREGULAR & set(form["inf"]) else 0
            flags |= FLAG_KATAKANA if KATAKANA.search(form["text"]) else 0
            key, value = (normalize(form["text"]), entry["id"], kind), (rank.form_rank(form, entry), flags)
            found[key] = min(found.get(key, value), value)  # Of two with the same key, the better one's.
    return [(*key, flags, order) for key, (order, flags) in found.items()]


def prefix_rows(forms: list[tuple]) -> list[tuple]:
    """forms: the sorted form rows. (prefix, place, entry, flags, rank) of the prefixes with many words."""
    ranges: dict[str, list] = {}
    for row in forms:
        for length in PREFIX_LENGTHS:
            if len(row[0]) >= length:
                ranges.setdefault(row[0][:length], []).append(row)
    out = []
    for prefix in sorted(p for p, rows in ranges.items() if len(rows) > PREFIX_MANY):
        best: dict[int, tuple] = {}
        visible = (r for r in ranges[prefix] if not r[3] & FLAG_SEARCH_ONLY)
        for norm, entry, _, flags, order in sorted(visible, key=lambda r: (r[4], len(r[0]), r[0], r[1])):
            best.setdefault(entry, (entry, flags, order))
            if len(best) == PREFIX_KEPT:
                break
        out += [(prefix, place, *row) for place, row in enumerate(best.values())]
    return out


def kanji_word_rows(entries: list[dict], known: set[str]) -> list[tuple]:
    words: dict[str, set] = {}
    for entry in entries:
        order = rank.entry_rank(entry)
        for form in entry["kanji"]:
            if not rank.SEARCH_ONLY & set(form["inf"]):
                for char in known & set(form["text"]):
                    words.setdefault(char, set()).add((order, entry["id"]))
    return sorted((ord(char), *row) for char, rows in words.items() for row in sorted(rows)[:WORDS_PER_KANJI])


def _bodies(table: str, db: Database, records: list[tuple], meta: dict, name: str) -> None:
    """records: rows whose last column is a record to compress."""
    compressor = Compressor([r[-1] for r in records])
    meta[f"zdict_{name}"] = compressor.dictionary
    db.rows(table, [(*r[:-1], compressor.pack(r[-1])) for r in records])


def _core_words(db: Database, words: Jmdict, entries: list[dict], levels: dict[int, int], meta: dict) -> None:
    tags = sorted(set(words.tags))
    tag_id = {(kind, code): i for i, (kind, code, _) in enumerate(tags, 1)}
    db.rows("tag", [(i, *tag) for i, tag in enumerate(tags, 1)])
    _bodies("entry", db, [(e["id"], rank.entry_rank(e), codec.pack_entry(e, tag_id, levels.get(e["id"], 0)))
                          for e in entries], meta, "entry")
    forms = sorted(row for e in entries for row in form_rows(e))
    db.rows("form", forms)
    db.rows("prefix_top", prefix_rows(forms))
    glosses = [g for e in entries
               for g in gloss.entry_glosses(e["id"], [s["gloss"] for s in e["senses"]], "eng", rank.entry_rank(e))]
    db.glosses("gloss_en", sorted(glosses))


def _core_kanji(db: Database, sources: Path, entries: list[dict], meta: dict, log: Log) -> None:
    dic = kanji.Kanjidic(sources / "kanjidic2/kanjidic2.xml.gz")
    characters = sorted(dic.characters(), key=lambda k: k["char"])
    parts = kanji.read_parts(sources / "kradzip/kradzip.zip")
    levels = jlpt.read_kanji(sources / "waller_kanji")
    _bodies("kanji", db, [(ord(k["char"]), kanji.pack_kanji(k, parts.get(k["char"], ""), levels.get(k["char"], 0)))
                          for k in characters], meta, "kanji")
    log("kanji with a JLPT level", sum(k["char"] in levels for k in characters))
    db.rows("kanji_reading", sorted((norm, ord(k["char"]), kind) for k in characters
                                    for norm, kind in kanji.reading_keys(k)))
    db.rows("kanji_word", kanji_word_rows(entries, {k["char"] for k in characters}))
    components = kanji.read_components(sources / "kradzip/kradzip.zip")
    db.rows("component", [(i, c["part"], c["shape"], c["strokes"], c["members"])
                          for i, c in enumerate(components, 1)])
    drawings = sorted(strokes.read_strokes(sources / "kanjivg/kanjivg.xml.gz"))
    _bodies("strokes", db, [(ord(char), strokes.pack_strokes(paths)) for char, paths in drawings], meta, "strokes")
    meta["kanjidic_date"] = dic.date
    for name, value in (("kanji", len(characters)), ("kanji with components", len(parts)),
                        ("components", len(components)), ("stroke drawings", len(drawings))):
        log(name, value)


def build_core(sources: Path, out: Path, meta: dict, log: Log) -> None:
    words = Jmdict(sources / "JMdict_e/JMdict_e.gz")
    entries = sorted(words.entries(), key=lambda e: e["id"])
    meta = {**meta, "package": "core", "jmdict_date": words.date, "entries": len(entries)}
    log("JMdict date", words.date)
    log("entries", len(entries))
    log("senses", sum(len(e["senses"]) for e in entries))
    log("glosses", sum(len(s["gloss"]) for e in entries for s in e["senses"]))
    levels = jlpt.read_words(sources / "jlpt_words")
    log("words with a JLPT level", sum(e["id"] in levels for e in entries))
    log("JLPT words not in JMdict now", len(levels.keys() - {e["id"] for e in entries}))
    db = Database(out, CORE_SCHEMA)
    _core_words(db, words, entries, levels, meta)
    _core_kanji(db, sources, entries, meta, log)
    db.finish(meta)


def _pack_example(sentences: tuple) -> bytes:
    p = codec.Packer()
    for s in sentences:
        p.num(s.id if s else 0)
        p.text(s.text if s else "")
        p.text(s.author if s else "")
    return p.getvalue()


def build_examples(sources: Path, out: Path, meta: dict, log: Log) -> None:
    words = Jmdict(sources / "JMdict_e_examp/JMdict_e_examp.gz")
    links = [(e["id"], s, x) for e in words.entries() for s, sense in enumerate(e["senses"]) for x in sense["examples"]]
    corpus = examples.read_corpus(sources, {x["id"] for _, _, x in links})
    stats: Counter = Counter()
    used, rows, others = {}, {}, {}
    for entry, sense, example in links:
        resolved = examples.resolve(example, corpus, stats)
        if resolved:
            if example["id"] not in used:
                others[example["id"]] = examples.translations(resolved[0], corpus, stats)
            used[example["id"]] = resolved
            rows[entry, sense, example["id"]] = example["word"]
    meta = {**meta, "package": "examples", "jmdict_date": words.date, "examples": len(used)}
    db = Database(out, EXAMPLES_SCHEMA)
    _bodies("example", db, [(i, _pack_example(used[i])) for i in sorted(used)], meta, "example")
    _bodies("translation", db, [(i, lang, _pack_example((s,))) for i in sorted(others)
                                for lang, s in sorted(others[i].items())], meta, "translation")
    db.rows("example_entry", sorted((*key, word) for key, word in rows.items()))
    db.finish(meta)
    log("examples in JMdict", len(links))
    log("examples used", len(rows))
    log("different sentences", len(used))
    for name, count in sorted(stats.items()):
        log(f"  {name}", count)


def build_spanish(sources: Path, out: Path, meta: dict, log: Log) -> None:
    words = Jmdict(sources / "JMdict/JMdict.gz")
    records, glosses = [], []
    for entry in words.entries("spa"):
        senses = [s["gloss"] for s in entry["senses"] if s["gloss"]]
        if senses:
            order = rank.entry_rank(entry)
            records.append((entry["id"], order, codec.pack_spanish(senses)))
            glosses += gloss.entry_glosses(entry["id"], senses, "spa", order)
    meta = {**meta, "package": "spanish", "jmdict_date": words.date, "entries": len(records)}
    db = Database(out, SPANISH_SCHEMA)
    _bodies("entry", db, sorted(records), meta, "entry")
    db.glosses("gloss_es", sorted(glosses))
    characters = kanji.Kanjidic(sources / "kanjidic2/kanjidic2.xml.gz").characters()
    meanings = [(ord(k["char"]), codec.pack_spanish([[(None, m) for m in k["meanings"]["es"]]]))
                for k in characters if k["meanings"]["es"]]
    _bodies("kanji_es", db, sorted(meanings), meta, "kanji_es")
    db.finish(meta)
    log("Spanish entries", len(records))
    log("Spanish glosses", len(glosses))
    log("kanji with Spanish", len(meanings))


def build_names(sources: Path, out: Path, meta: dict, log: Log) -> None:
    """Each name as shown (head, its reading when the head isn't kana, its kinds as bits of name_type, its
    translations), and every written form and reading as a search key. Numbered from NAME_FIRST, the most used
    first (name_rank.py): the app (1.0 too) lists the names of a key by their number."""
    source = Jmnedict(sources / "JMnedict/JMnedict.xml.gz")
    bit = {code: i for i, (code, _) in enumerate(source.types)}
    names, forms = [], set()
    for number, entry in enumerate(name_rank.ranked(list(source.entries())), NAME_FIRST):
        kanji, kana = entry["kanji"], entry["kana"]
        types = sum(1 << bit[code] for code in entry["types"])
        names.append((number, kanji[0] if kanji else kana[0], kana[0] if kanji else "", types,
                      "; ".join(entry["trans"])))
        forms.update((normalize(text), number) for text in kanji + kana)
    meta = {**meta, "package": "names", "jmdict_date": source.date, "names": len(names), "name_order": NAME_ORDER}
    db = Database(out, NAMES_SCHEMA)
    db.rows("name_type", [(i, code, name) for i, (code, name) in enumerate(source.types)])
    db.rows("name", names)
    db.rows("name_form", sorted(forms))
    db.finish(meta)
    log("names", len(names))
    log("name forms", len(forms))
