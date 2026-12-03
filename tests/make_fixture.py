#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Small sources in the real formats, written by hand, and the databases built from them:

    python3 -I tests/make_fixture.py OUT"""
import bz2
import gzip
import sys
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))

import build_db  # noqa: E402

DTD = """<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE JMdict [
<!ELEMENT JMdict (entry*)>
<!-- <dial> (dialect) entities -->
<!ENTITY ksb "Kansai-ben">
<!-- <field> entities -->
<!ENTITY food "food, cooking">
<!-- <ke_inf> (kanji info) entities -->
<!ENTITY sK "search-only kanji form">
<!ENTITY rK "rarely used kanji form">
<!-- <misc> (miscellaneous) entities -->
<!ENTITY uk "word usually written using kana alone">
<!ENTITY arch "archaic">
<!-- <pos> (part-of-speech) entities -->
<!ENTITY n "noun (common) (futsuumeishi)">
<!ENTITY v1 "Ichidan verb">
<!ENTITY v5r "Godan verb with 'ru' ending">
<!ENTITY vs "noun or participle which takes the aux. verb suru">
<!ENTITY vs-i "suru verb - included">
<!ENTITY vt "transitive verb">
<!ENTITY adj-i "adjective (keiyoushi)">
<!-- <re_inf> (reading info) entities -->
<!ENTITY sk "search-only kana form">
]>
<!-- JMdict created: 2026-12-01 -->
<JMdict>
"""


def word(number: int, kanji: list[str], kana: list[str], *senses: str) -> str:
    k = "".join(f"<k_ele><keb>{t.split('/')[0]}</keb>{_marks(t, 'ke')}</k_ele>" for t in kanji)
    r = "".join(f"<r_ele><reb>{t.split('/')[0]}</reb>{_marks(t, 're')}</r_ele>" for t in kana)
    s = "".join(f"<sense>{t}</sense>" for t in senses)
    return f"<entry><ent_seq>{number}</ent_seq>{k}{r}{s}</entry>\n"


def _marks(text: str, prefix: str) -> str:
    out = ""
    for mark in text.split("/")[1:]:
        out += f"<{prefix}_inf>&{mark};</{prefix}_inf>" if mark in ("sK", "rK", "sk") else (
            f"<{prefix}_pri>{mark}</{prefix}_pri>")
    return out


def sense(pos: str, *glosses: str, extra: str = "") -> str:
    tags = "".join(f"<pos>&{p};</pos>" for p in pos.split())
    return tags + extra + "".join(f"<gloss>{g}</gloss>" for g in glosses)


TEST_EXAMPLE = ('<example><ex_srce exsrc_type="tat">{0}</ex_srce><ex_text>{1}</ex_text>'
                '<ex_sent xml:lang="jpn">{2}</ex_sent><ex_sent xml:lang="eng">{3}</ex_sent></example>')
SPANISH = '<sense><gloss xml:lang="spa">comer</gloss><gloss xml:lang="spa">ingerir (un alimento)</gloss></sense>'


def words(examples: bool = False, spanish: bool = False) -> str:
    example = (TEST_EXAMPLE.format(1, "食べた", "りんごを食べた。", "I ate an apple.")
               + TEST_EXAMPLE.format(2, "食べる", "魚を食べる。", "Eat fish.")
               + TEST_EXAMPLE.format(3, "食べる", "もう無い。", "Gone.")) if examples else ""
    taberu = word(1000, ["食べる/ichi1/nf25", "喰べる/sK"], ["たべる/ichi1/nf25"],
                  sense("v1 vt", "to eat") + example, "<gloss>to live on (e.g. a salary)</gloss><gloss>to live off</gloss>")
    if spanish:
        taberu = taberu.replace("</entry>", SPANISH + "</entry>")
    return (taberu
            + word(1010, ["食べ物/ichi1"], ["たべもの/ichi1"], sense("n", "food", extra="<field>&food;</field>"))
            + word(1020, ["勉強/ichi1"], ["べんきょう/ichi1"], sense("n vs vt", "study", "diligence"))
            + word(1030, ["為る/rK"], ["する/ichi1"], sense("vs-i", "to do", extra="<misc>&uk;</misc>"))
            + word(1040, ["珈琲"], ["コーヒー/gai1/ichi1"], sense(
                "n", "coffee", extra='<misc>&uk;</misc><lsource xml:lang="dut">koffie</lsource>'))
            + word(1050, ["橋/ichi1"], ["はし/ichi1"], sense("n", "bridge"))
            + word(1060, ["箸/spec1"], ["はし/spec1"], sense("n", "chopsticks", extra="<field>&food;</field>"))
            + word(1070, ["端"], ["はし", "はた"], sense("n", "end", 'edge &amp; "tip"'))
            + word(1080, ["高い/ichi1"], ["たかい/ichi1"], sense("adj-i", "high", "tall"), sense("adj-i", "expensive"))
            + word(1090, [], ["バス/ichi1"], sense("n", "bus"))
            + word(1100, ["走る/ichi1"], ["はしる/ichi1"], sense("v5r", "to run"))
            + word(1110, [], ["ばす"], sense("n", "made-up", extra="<misc>&arch;</misc>"))
            + word(1120, ["彼処"], ["あそこ", "あしこ/sk"], sense("n", "over there", extra=(
                "<stagr>あそこ</stagr><xref>どこ・1</xref><ant>ここ</ant><misc>&uk;</misc><s_inf>a note</s_inf>"
                "<dial>&ksb;</dial>"))))


KANJIDIC = """<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE kanjidic2 [
<!ELEMENT kanjidic2 (header,character*)>
]>
<kanjidic2><header><date_of_creation>2026-12-01</date_of_creation></header>
<character><literal>食</literal><radical><rad_value rad_type="classical">184</rad_value></radical>
<misc><grade>2</grade><stroke_count>9</stroke_count><freq>328</freq><jlpt>4</jlpt></misc>
<reading_meaning><rmgroup><reading r_type="pinyin">shi2</reading><reading r_type="ja_on">ショク</reading>
<reading r_type="ja_kun">た.べる</reading><meaning>eat</meaning><meaning>food</meaning>
<meaning m_lang="es">comida</meaning></rmgroup><nanori>ぐい</nanori></reading_meaning></character>
<character><literal>橋</literal><radical><rad_value rad_type="classical">75</rad_value></radical>
<misc><stroke_count>16</stroke_count></misc></character>
</kanjidic2>
"""
KANJIVG = """<?xml version="1.0" encoding="UTF-8"?>
<kanjivg xmlns:kvg='http://kanjivg.tagaini.net'>
<kanji id="kvg:kanji_098df">
<g id="kvg:098df" kvg:element="食"><path id="kvg:098df-s1" d="M10,20c1.5,2,3-4,5.25,6S30,40,50.123,60"/>
<path id="kvg:098df-s2" d="M 1 2 C 3 4 5 6 7 8"/></g>
</kanji>
</kanjivg>
"""


NAMES_DTD = """<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE JMnedict [
<!ELEMENT JMnedict (entry*)>
<!-- <name_type> entities -->
<!ENTITY fem "female given name or forename">
<!ENTITY given "given name or forename, gender not specified">
<!ENTITY person "full name of a particular person">
<!ENTITY place "place name">
<!ENTITY surname "family or surname">
]>
<!-- JMnedict created: 2026-12-01 -->
<JMnedict>
"""


def name(number: int, kanji: list[str], kana: list[str], *trans: tuple[list[str], list[str]], marked: bool = False) -> str:
    k = "".join(f"<k_ele><keb>{t}</keb></k_ele>" for t in kanji)
    pri = "<re_pri>spec1</re_pri>" if marked else ""
    r = "".join(f"<r_ele><reb>{t}</reb>{pri}</r_ele>" for t in kana)
    t = "".join("<trans>" + "".join(f"<name_type>&{c};</name_type>" for c in types)
                + "".join(f"<trans_det>{d}</trans_det>" for d in details) + "</trans>" for types, details in trans)
    return f"<entry><ent_seq>{number}</ent_seq>{k}{r}{t}</entry>\n"


def names() -> str:
    """In the package, by how much they're used (tools/kdb/name_rank.py): 田中 たなか (5000001), 東京, 田中
    (5000004), 角栄, 佐藤, 栄作 (each once: in 田中角栄, 佐藤栄作 or 東京駅), then 東京駅 (marked well known), 他中,
    田中角栄, 里 and 佐藤栄作 (with kanji), then さくら and タナカ."""
    return (name(5000000, ["他中"], ["たなか"], (["surname"], ["Tanaka"]))
            + name(5000001, ["田中"], ["たなか"], (["surname"], ["Tanaka"]))
            + name(5000002, [], ["さくら", "サクラ"], (["fem", "given"], ["Sakura"]))
            + name(5000003, ["東京", "東亰"], ["とうきょう"], (["place"], ["Tokyo", "Tokyo (capital)"]))
            + name(5000004, ["田中"], ["たなか", "でんちゅう"], (["place"], ["Tanaka"]), (["surname"], ["Denchuu"]))
            + name(5000005, [], ["タナカ"], (["surname"], ["Tanaka"]))
            + name(5000006, ["田中角栄"], ["たなかかくえい"], (["person"], ["Tanaka Kakuei"]))
            + name(5000007, ["角栄"], ["かくえい"], (["given"], ["Kakuei"]))
            + name(5000008, ["東京駅"], ["とうきょうえき"], (["place"], ["Tokyo Station"]), marked=True)
            + name(5000009, ["佐藤"], ["さとう"], (["surname"], ["Satō"]))
            + name(5000010, ["里"], ["さと"], (["given"], ["Sato"]))
            + name(5000011, ["佐藤栄作"], ["さとうえいさく"], (["person"], ["Satō Eisaku"]))
            + name(5000012, ["栄作"], ["えいさく"], (["given"], ["Eisaku"])))


def write_sources(folder: Path) -> None:
    def put(name: str, text: str, opener: object = gzip.open) -> None:
        path = folder / name
        path.parent.mkdir(parents=True, exist_ok=True)
        with opener(path, "wt", encoding="utf-8") as f:
            f.write(text)

    end = "</JMdict>\n"
    put("JMdict_e/JMdict_e.gz", DTD + words() + end)
    put("JMdict_e_examp/JMdict_e_examp.gz", DTD + words(examples=True) + end)
    put("JMdict/JMdict.gz", DTD + words(spanish=True) + end)
    put("JMnedict/JMnedict.xml.gz", NAMES_DTD + names() + "</JMnedict>\n")
    put("kanjidic2/kanjidic2.xml.gz", KANJIDIC)
    put("kanjivg/kanjivg.xml.gz", KANJIVG)
    (folder / "kradzip").mkdir(exist_ok=True)
    with zipfile.ZipFile(folder / "kradzip/kradzip.zip", "w") as z:
        z.writestr("kradfile", "# x\n食 : 食 夭\n橋 : 木 夭\n".encode("euc_jp"))
        z.writestr("kradfile2", b"# x\n")
        z.writestr("radkfilex", "# x\n$ 木 4\n橋\n$ 化 2 js01\n$ 夭 4\n橋食\n$ 食 9\n食\n".encode("euc_jp"))

    for level in range(1, 6):
        words_of = {5: "1000,たべる,食べる,to eat\n", 3: "1000,たべる,食べる,to eat\n1010,たべもの,食べ物,food\n,,x,none\n"}.get(level, "")
        for name, text in (("jlpt_words/n{}.csv", "jmdict_seq,kana,kanji,waller_definition\n" + words_of),
                           ("waller_kanji/kanji-eng-n{}.json", '[{"front": "食", "back": "eat"}]' if level == 4 else "[]")):
            path = folder / name.format(level)
            path.parent.mkdir(exist_ok=True)
            path.write_text(text, encoding="utf-8", newline="\n")

    put("tatoeba_jpn/jpn_sentences_detailed.tsv.bz2",
        "1\tjpn\tりんごを食べた。\tann\t\\N\t\\N\n2\tjpn\t魚を食べる。\t\\N\t\\N\t\\N\n", bz2.open)
    put("tatoeba_eng/eng_sentences_detailed.tsv.bz2",
        "11\teng\tAn apple was eaten.\tbob\t\\N\t\\N\n12\teng\tI ate an apple.\tcid\t\\N\t\\N\n", bz2.open)
    put("tatoeba_spa/spa_sentences_detailed.tsv.bz2", "21\tspa\tComí una manzana.\tdea\t\\N\t\\N\n", bz2.open)
    put("tatoeba_jpn_eng/jpn-eng_links.tsv.bz2", "1\t11\n1\t12\n", bz2.open)
    put("tatoeba_jpn_spa/jpn-spa_links.tsv.bz2", "1\t21\n", bz2.open)
    # German: two, the oldest with an author is taken; French: only one without an author; the rest: none.
    sentences = {"deu": "31\tdeu\tIch aß einen Apfel.\tema\t\\N\t\\N\n32\tdeu\tIch habe einen Apfel gegessen.\tfin\t\\N\t\\N\n",
                 "fra": "41\tfra\tJ'ai mangé une pomme.\t\\N\t\\N\t\\N\n"}
    links = {"deu": "1\t32\n1\t31\n", "fra": "1\t41\n"}
    for code in ("deu", "fra", "ita", "por", "kor", "cmn"):
        put(f"tatoeba_{code}/{code}_sentences_detailed.tsv.bz2", sentences.get(code, ""), bz2.open)
        put(f"tatoeba_jpn_{code}/jpn-{code}_links.tsv.bz2", links.get(code, ""), bz2.open)


def main() -> None:
    out = Path(sys.argv[1])
    write_sources(out / "sources")
    for package in build_db.PACKAGES:
        build_db.build(package, out / "sources", out, "{}")


if __name__ == "__main__":
    main()
