# SPDX-License-Identifier: AGPL-3.0-or-later
"""The converter's own tests (make -C tests pytest)."""
import bz2
import gzip
import sqlite3
import sys
import zipfile
from collections import Counter
from pathlib import Path

import pytest
import zstandard

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tests")]

import build_db  # noqa: E402
import check_db  # noqa: E402
import make_fixture  # noqa: E402
import make_manifest  # noqa: E402
import make_release  # noqa: E402
import lang_check  # noqa: E402
import make_rules  # noqa: E402
from kdb import DataError, examples, gloss, jmdict, kanji, name_rank, packages, rank, strokes  # noqa: E402
from kdb import names as jmnedict  # noqa: E402
from kdb.codec import Packer  # noqa: E402
from kdb.norm import normalize  # noqa: E402


@pytest.fixture(scope="module")
def sources(tmp_path_factory: pytest.TempPathFactory) -> Path:
    folder = tmp_path_factory.mktemp("sources")
    make_fixture.write_sources(folder)
    return folder


def write_jmdict(folder: Path, body: str, dtd: str = make_fixture.DTD) -> Path:
    path = folder / "x.gz"
    with gzip.open(path, "wt", encoding="utf-8") as f:
        f.write(dtd + body + "</JMdict>\n")
    return path


def entry_xml(inside: str = "", reading: str = "", sense: str = "<pos>&n;</pos><gloss>x</gloss>") -> str:
    return f"<entry><ent_seq>1</ent_seq><r_ele><reb>あ</reb>{reading}</r_ele><sense>{sense}</sense>{inside}</entry>"


@pytest.mark.parametrize("text, expected", [
    ("コーヒー", "こおひい"), ("ｶﾞｯｺｳ", "がっこう"), ("ＡＢＣ", "abc"), ("・", "・"), ("ンー", "んー"), ("a b", "ab"),
    ("ファースト・クラス", "ふぁあすとくらす"), ("〜", "~"),
])
def test_normalize(text: str, expected: str) -> None:
    assert normalize(text) == expected
    assert check_db.key(text) == expected


@pytest.mark.parametrize("body", [
    entry_xml(sense="<pos>&nosuch;</pos><gloss>x</gloss>"),
    entry_xml(inside="<bonus/>"),
    entry_xml(reading="<re_pri>news9</re_pri>"),
    entry_xml(sense='<pos>&n;</pos><gloss g_type="odd">x</gloss>'),
    entry_xml(sense="<pos>&n;</pos><gloss>x</gloss><extra/>"),
])
def test_unknown_data_stops_the_converter(tmp_path: Path, body: str) -> None:
    with pytest.raises(DataError):
        list(jmdict.Jmdict(write_jmdict(tmp_path, body)).entries())


def test_other_formats_stop_the_converter(tmp_path: Path) -> None:
    with pytest.raises(DataError):
        jmdict.Jmdict(write_jmdict(tmp_path, "", make_fixture.DTD.replace("<JMdict>\n", "<JMdict_NG>\n")))
    with pytest.raises(DataError):
        jmdict.Jmdict(write_jmdict(tmp_path, "", make_fixture.DTD.replace("created", "made")))
    with pytest.raises(DataError):
        jmdict.Jmdict(write_jmdict(tmp_path, "", make_fixture.DTD.replace("<dial>", "<other>")))


def test_doctype_is_never_parsed(tmp_path: Path) -> None:
    bomb = make_fixture.DTD.replace("]>", '<!ENTITY a0 "lol">\n<!ENTITY a1 "&a0;&a0;">\n]>')
    found = list(jmdict.Jmdict(write_jmdict(tmp_path, entry_xml(sense="<pos>&a1;</pos><gloss>x</gloss>"), bomb)).entries())
    assert found[0]["senses"][0]["pos"] == ["a1"]  # Its name, never what it stands for.


def test_sense_takes_the_earlier_part_of_speech(sources: Path) -> None:
    word = next(jmdict.Jmdict(sources / "JMdict_e/JMdict_e.gz").entries())
    assert [s["pos"] for s in word["senses"]] == [["v1", "vt"]] * 2


def form(marks: list[str], inf: list[str] = []) -> dict:
    return {"pri": marks, "inf": inf}


def word(pri: list[str], pos: str = "n", misc: list[str] = []) -> dict:
    return {"kanji": [form(pri)], "kana": [form([])], "senses": [{"misc": misc, "pos": [pos]}]}


def test_rank_order() -> None:
    assert rank.marks_rank(["ichi1", "news1", "nf01"]) < rank.marks_rank(["news1", "nf20"]) < rank.marks_rank([])
    assert rank.marks_rank(["ichi1"]) == rank.NF_BASE + 5 - 35
    plain = word(["ichi1"])
    assert rank.entry_rank(plain) < rank.entry_rank(word(["ichi1"], "suf"))
    assert rank.entry_rank(plain) < rank.entry_rank(word(["ichi1"], misc=["vulg"]))
    assert rank.entry_rank(word([])) < rank.entry_rank(word([], misc=["arch"]))
    assert rank.form_rank(plain["kana"][0], plain) == rank.OTHER_FORM_BEST
    assert rank.form_rank(form([], ["sK"]), plain) > rank.form_rank(form([]), plain)


def test_gloss_order() -> None:
    assert gloss.word_count("to eat (a meal)", "eng") == gloss.word_count("eat", "eng") == 1
    assert gloss.word_count("la casa", "spa") == 1 and gloss.word_count("to", "eng") == 1
    assert gloss.gloss_cost("eat", "eng", 0, 0, 10) < gloss.gloss_cost("eat well", "eng", 0, 0, 10)
    assert gloss.gloss_cost("eat", "eng", 0, 0, 10) < gloss.gloss_cost("work (to eat)", "eng", 0, 0, 10)


def test_conjugation_classes() -> None:
    def bits(*codes: str) -> int:
        return packages.conjugation_bits({"senses": [{"pos": list(codes)}]})

    assert bits("v5k-s", "vt") == packages.CLASS_BITS["v5"] and bits("n") == 0
    assert bits("v1", "vs") == packages.CLASS_BITS["v1"] | packages.CLASS_BITS["suru-noun"]
    assert bits("v5aru") == packages.CLASS_BITS["v5"] and bits("vs-i") == packages.CLASS_BITS["vs"]


def test_prefixes_with_many_words_are_listed() -> None:
    rows = sorted((f"か{i:04}", i, 1, 0, i % 7) for i in range(packages.PREFIX_MANY + 1))
    listed = packages.prefix_rows(rows)
    assert len([r for r in listed if r[0] == "か"]) == packages.PREFIX_KEPT
    assert listed[0] == ("か", 0, 0, 0, 0)
    assert packages.prefix_rows(rows[:10]) == []


@pytest.mark.parametrize("path, start, last", [
    ("M1,2c1,1,2,2,3,3", (1, 2), (4, 5)), ("m1 2C1 1 2 2 3 3", (1, 2), (3, 3)),
    ("M0,0c1,1,2,2,3,3s1,1,2,2", (0, 0), (5, 5)), ("M10.5-3c.5.5,1-1,2,2", (10.5, -3), (12.5, -1)),
])
def test_strokes(path: str, start: tuple, last: tuple) -> None:
    got, curves = strokes.path_curves(path)
    assert tuple(map(float, got)) == start and tuple(map(float, curves[-1][2])) == last


@pytest.mark.parametrize("path", ["", "M1,2L3,4", "c1,1,2,2,3,3", "M1", "M1,2M3,4", "M1,2 3,4", "M1,2c1,1", "M0,0A1", "1,2"])
def test_unknown_strokes_stop_the_converter(path: str) -> None:
    with pytest.raises(DataError):
        strokes.path_curves(path)


def test_kanji_readings() -> None:
    keys = kanji.reading_keys({"on": ["ショク"], "kun": ["た.べる", "-や"], "names": ["ぐい"]})
    assert keys == {("しょく", 0), ("たべる", 1), ("た", 2), ("や", 1), ("ぐい", 3)}


def test_examples_need_an_author() -> None:
    sentence = examples.Sentence
    corpus = examples.Corpus({1: sentence(1, "本だ", "ann"), 2: sentence(2, "本だ", "")},
                             {5: sentence(5, "A book", ""), 6: sentence(6, "Book!", "bob")}, {}, {1: [5, 6]}, {})
    wanted = {"id": 1, "word": "本", "sentences": {"jpn": "本だ", "eng": "A book"}}
    japanese, english, spanish = examples.resolve(wanted, corpus, Counter())
    assert japanese.author == "ann" and english.id == 6 and spanish is None
    assert examples.resolve({**wanted, "id": 2}, corpus, Counter()) is None
    assert examples.resolve({**wanted, "id": 3}, corpus, Counter()) is None
    assert examples.resolve({**wanted, "word": "水"}, corpus, Counter()) is None


def test_translations_need_an_author_and_the_oldest_wins(sources: Path, tmp_path: Path) -> None:
    build_db.build("examples", sources, tmp_path, "{}")
    db = sqlite3.connect(tmp_path / "kd2-examples-20261201.db")
    rows = db.execute("SELECT example, lang FROM translation").fetchall()
    assert rows == [(1, "de")]  # French has no author; the others have none.
    raw = db.execute("SELECT value FROM meta WHERE key='zdict_translation'").fetchone()[0]
    body = db.execute("SELECT body FROM translation").fetchone()[0]
    unpack = zstandard.ZstdDecompressor(dict_data=zstandard.ZstdCompressionDict(raw) if raw else None)
    assert "Ich aß einen Apfel." in unpack.decompress(body).decode("utf-8")
    db.close()


def test_bad_sentence_file(tmp_path: Path) -> None:
    path = tmp_path / "x.bz2"
    with bz2.open(path, "wt") as f:
        f.write("1\tjpn\n")
    with pytest.raises(DataError):
        examples.read_sentences(path, {1})


def test_packer() -> None:
    p = Packer()
    p.num(300)
    p.signed(-3)
    p.texts(["é"])
    assert p.getvalue() == b"\xac\x02\x05\x01\x02\xc3\xa9"
    with pytest.raises(ValueError):
        p.num(-1)
    with pytest.raises(ValueError):
        p.text("a\0")


def test_same_sources_give_the_same_file(sources: Path, tmp_path: Path) -> None:
    for package in build_db.PACKAGES:
        (tmp_path / "a").mkdir(exist_ok=True)
        (tmp_path / "b").mkdir(exist_ok=True)
        one = build_db.build(package, sources, tmp_path / "a", "{}")
        assert build_db.build(package, sources, tmp_path / "b", "{}") == one


@pytest.fixture()
def core(sources: Path, tmp_path: Path) -> Path:
    return tmp_path / build_db.build("core", sources, tmp_path, "{}")["file"]


def failures(path: Path, sources: Path) -> int:
    db = sqlite3.connect(path)
    fails = check_db.Failures()
    with pytest.MonkeyPatch.context() as patch:
        patch.setattr(check_db, "SAMPLE_WORDS", 14)
        check_db.check_words(db, sources / "JMdict_e/JMdict_e.gz", fails)
    check_db.check_kanji(db, sources / "kanjidic2/kanjidic2.xml.gz", fails)
    check_db.check_components(db, fails)
    check_db.check_strokes(db, sources / "kanjivg/kanjivg.xml.gz", fails)
    db.close()
    return fails.count


def test_checker_agrees(core: Path, sources: Path) -> None:
    assert failures(core, sources) == 0


@pytest.mark.parametrize("damage", [
    "DELETE FROM entry WHERE id=1010",
    "UPDATE entry SET body=(SELECT body FROM entry WHERE id=1010) WHERE id=1020",
    "DELETE FROM form WHERE norm='はし' AND entry=1060",
    "INSERT INTO form VALUES('x', 1010, 0, 0, 0)",
    "INSERT INTO gloss_en(rowid, text) VALUES(128, 'eat')",
    "UPDATE kanji SET body=(SELECT body FROM kanji WHERE cp=39135) WHERE cp!=39135",
    "UPDATE tag SET name='other' WHERE code='n'",
])
def test_checker_sees_damage(core: Path, sources: Path, damage: str) -> None:
    db = sqlite3.connect(core)
    db.execute(damage)
    db.commit()
    db.close()
    assert failures(core, sources) > 0


def test_unknown_rules_stop(capsys: pytest.CaptureFixture) -> None:
    with pytest.raises(DataError):
        make_rules.parse_rules("const nothing = 1;")
    with pytest.raises(DataError):
        list(make_rules.cases("{term: 'x' broken},"))


def test_manifest_never_has_spanish(sources: Path, tmp_path: Path) -> None:
    for name in build_db.PACKAGES:
        build_db.build(name, sources, tmp_path, "{}")
    manifest = make_manifest.make(tmp_path, "20261201", tmp_path / "release")
    assert [p["package"] for p in manifest["packages"]] == ["core", "examples"]
    assert all(p["sha256"] == make_manifest.sha256((tmp_path / "release" / p["file"]).read_bytes())
               for p in manifest["packages"])
    with pytest.raises(ValueError):
        make_manifest.package(tmp_path / "kd2-spanish-20261201.db", tmp_path)


def test_release_has_the_loose_files_the_app_downloads(sources: Path, tmp_path: Path) -> None:
    """The .zst of each published database next to the zip: whole, with the size and checksum in the frame, as
    source/datawrite.c wants them; and in SHA256SUMS. The Spanish one never."""
    for name in build_db.PACKAGES:
        build_db.build(name, sources, tmp_path, "{}")
    licenses = tmp_path / "licenses"
    for path in make_release.DATA_LICENSES:
        (licenses / path).parent.mkdir(parents=True, exist_ok=True)
        (licenses / path).write_text("license", encoding="utf-8")
    nro = tmp_path / "KaiJisho.nro"
    nro.write_bytes(b"NRO")
    made = make_release.make(tmp_path, "20261201", licenses, nro, tmp_path / "release")
    names = [p.name for p in made]
    assert names == ["KaiJisho.nro", "kaijisho-data2-20261201.zip", "kd2-core-20261201.db.zst",
                     "kd2-examples-20261201.db.zst", "kd2-names-20261201.db.zst"]
    with zipfile.ZipFile(made[1]) as z:  # The names only loose: they're optional.
        assert not [n for n in z.namelist() if "names" in n]
    sums = (tmp_path / "release" / "SHA256SUMS").read_text(encoding="utf-8")
    for path in made[2:]:
        packed = path.read_bytes()
        params = zstandard.get_frame_parameters(packed)
        raw = (tmp_path / path.name[:-4]).read_bytes()
        assert params.content_size == len(raw) and params.has_checksum
        assert zstandard.ZstdDecompressor().decompress(packed) == raw
        assert f"{make_manifest.sha256(packed)}  {path.name}" in sums
    assert not list((tmp_path / "release").glob("*spanish*"))


def test_names_package(sources: Path, tmp_path: Path) -> None:
    made = build_db.build("names", sources, tmp_path, "{}")
    assert made["file"] == "kd2-names-20261201.db"
    db = sqlite3.connect(tmp_path / made["file"])
    meta = dict(db.execute("SELECT key, value FROM meta"))
    assert meta["package"] == "names" and meta["jmdict_date"] == "2026-12-01" and "JMnedict" in meta["license"]
    bits = {code: 1 << i for i, code in db.execute("SELECT id, code FROM name_type")}
    rows = {r[0]: r[1:] for r in db.execute("SELECT id, head, reading, types, trans FROM name")}
    # Numbered from 5000000, the most used first (tools/kdb/name_rank.py; make_fixture.names says why).
    assert [rows[i][0] for i in sorted(rows)] == ["田中", "東京", "田中", "角栄", "佐藤", "栄作", "東京駅", "他中",
                                                  "田中角栄", "里", "佐藤栄作", "さくら", "タナカ"]
    assert min(rows) == 5000000 and max(rows) == 5000012
    assert rows[5000000] == ("田中", "たなか", bits["surname"], "Tanaka")
    assert rows[5000011] == ("さくら", "", bits["fem"] | bits["given"], "Sakura")
    assert rows[5000001] == ("東京", "とうきょう", bits["place"], "Tokyo; Tokyo (capital)")
    assert rows[5000002] == ("田中", "たなか", bits["place"] | bits["surname"], "Tanaka; Denchuu")
    forms = set(db.execute("SELECT norm, name FROM name_form WHERE name IN (5000000, 5000001, 5000002, 5000011)"))
    assert forms == {("田中", 5000000), ("たなか", 5000000), ("さくら", 5000011), ("東京", 5000001), ("東亰", 5000001),
                     ("とうきょう", 5000001), ("田中", 5000002), ("たなか", 5000002), ("でんちゅう", 5000002)}
    # The app's query (source/kd_db.c, the same in 1.0) gives them in that order.
    found = db.execute("SELECT n.head FROM name_form f JOIN name n ON n.id=f.name WHERE f.norm=? ORDER BY n.id",
                       ("たなか",)).fetchall()
    assert [h for h, in found] == ["田中", "田中", "他中", "タナカ"]
    db.close()


def name_entry(number: int, kanji: list[str], kana: list[str], types: list[str], marked: bool = False) -> dict:
    return {"id": number, "kanji": kanji, "kana": kana, "types": types, "trans": [], "marked": marked}


def test_names_used_in_full_names_come_first() -> None:
    entries = [name_entry(1, ["他中"], ["たなか"], ["surname"]), name_entry(2, ["田中"], ["たなか"], ["surname"]),
               name_entry(3, ["田中"], ["たなた"], ["surname"]), name_entry(4, ["角栄"], ["かくえい"], ["given"]),
               name_entry(5, ["田中角栄"], ["たなかかくえい"], ["person"]),
               name_entry(6, ["田中真紀子"], ["たなかまきこ"], ["person"]),
               name_entry(7, ["真紀子"], ["まきこ"], ["fem"])]
    count = name_rank.uses(entries)
    # A person's name counts only where both parts are names: 田中|角栄, not 田中角|栄.
    assert count[("田中", "たなか")] == 2 and count[("角栄", "かくえい")] == 1 and count[("田中", "たなた")] == 0
    assert count[("田中角", "たなかかく")] == 0 and count[("栄", "えい")] == 0
    assert [e["id"] for e in name_rank.ranked(entries)] == [2, 4, 7, 1, 3, 5, 6]


def test_names_other_names_start_with() -> None:
    entries = [name_entry(1, ["東亰"], ["とうきょう"], ["place"]), name_entry(2, ["東京"], ["とうきょう"], ["place"]),
               name_entry(3, ["東京駅"], ["とうきょうえき"], ["station"]), name_entry(4, [], ["とうきょう"], ["fem"]),
               name_entry(5, ["東教"], ["とうきょう"], ["surname"], marked=True)]
    # 東京 starts 東京駅; then the marked one, then kanji before kana, then JMnedict's order.
    assert [e["id"] for e in name_rank.ranked(entries)] == [2, 5, 1, 3, 4]


def test_names_marked_well_known(tmp_path: Path) -> None:
    body = ("<entry><ent_seq>1</ent_seq><k_ele><keb>東京駅</keb></k_ele><r_ele><reb>とうきょうえき</reb>"
            "<re_pri>spec1</re_pri></r_ele><trans><name_type>&place;</name_type></trans></entry>"
            "<entry><ent_seq>2</ent_seq><r_ele><reb>さくら</reb></r_ele><trans><name_type>&fem;</name_type></trans></entry>")
    path = tmp_path / "n.gz"
    with gzip.open(path, "wt", encoding="utf-8") as f:
        f.write(make_fixture.NAMES_DTD + body + "</JMnedict>\n")
    assert [e["marked"] for e in jmnedict.Jmnedict(path).entries()] == [True, False]


NAME = "<entry><ent_seq>1</ent_seq>{}</entry>"


@pytest.mark.parametrize("body", [
    NAME.format("<r_ele><reb>あ</reb></r_ele><trans><name_type>&nosuch;</name_type></trans>"),
    NAME.format("<r_ele><reb>あ</reb></r_ele><trans><bonus/></trans>"),
    NAME.format("<r_ele><reb>あ</reb><extra/></r_ele><trans/>"),
    NAME.format("<k_ele><keb>亜</keb></k_ele><trans><trans_det>a</trans_det></trans>"),
])
def test_unknown_name_data_stops_the_converter(tmp_path: Path, body: str) -> None:
    path = tmp_path / "n.gz"
    with gzip.open(path, "wt", encoding="utf-8") as f:
        f.write(make_fixture.NAMES_DTD + body + "</JMnedict>\n")
    with pytest.raises(DataError):
        list(jmnedict.Jmnedict(path).entries())


def test_rule_tables_are_what_the_tool_writes(capsys: pytest.CaptureFixture) -> None:
    tables = [("yomitan_rules/japanese-transforms.js", make_rules.write_rules, "source/kd_rules_table.h"),
              ("yomitan_tests/japanese-transforms.test.js", make_rules.write_cases, "tests/yomitan_cases.tsv")]
    for name, write, path in tables:
        source = ROOT / "data/dl" / name
        if not source.exists():
            pytest.skip("Yomitan's files aren't downloaded")
        write(source.read_text(encoding="utf-8"), "26.11.25.0")
        assert capsys.readouterr().out == (ROOT / path).read_text(encoding="utf-8")


@pytest.mark.parametrize("lang, name", [("es", "Español (Latinoamérica)"), ("fr", "Français"), ("it", "Italiano"),
                                        ("pt", "Português (Brasil)"), ("de", "Deutsch"), ("ja", "日本語"),
                                        ("zh", "简体中文"), ("ko", "한국어")])
def test_language_files_are_whole(lang: str, name: str) -> None:
    """Every text of the code translated, with the same placeholders, and nothing left over (tools/lang_check.py)."""
    path = ROOT / "assets" / f"lang_{lang}.txt"
    code = lang_check.texts_in_code()
    pairs = lang_check.read_language(path)
    assert set(pairs) == set(code)
    assert all(lang_check.placeholders(t) == lang_check.placeholders(pairs[t]) for t in code)
    assert f"language = {name}" in path.read_text(encoding="utf-8").split("\n")
