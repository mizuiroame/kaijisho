# SPDX-License-Identifier: AGPL-3.0-or-later
"""The favorites' deck (source/apkg.c) opened as others open it (make -C tests apkg):
    apkg_check.py APKG_CLI FOLDER    writes decks with apkg_cli and reads them with zipfile and sqlite3, and with
                                     Anki itself when the anki library is installed (the kaicards-host image)
    apkg_check.py --anki FILE...     only Anki's import, of decks already written
"""
import hashlib
import json
import re
import sqlite3
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

WORDS = [
    (1358280, "食べる", "たべる", "to eat"),
    (1225760, "ラーメン", "", "ramen <noodles> & soup"),
    (1000000, "日本", "にほん", 'Japan; "Nippon"'),
]


def write(cli: str, path: Path, words: list) -> None:
    lines = "".join(f"{e}\t{w}\t{r}\t{m}\n" for e, w, r, m in words)
    subprocess.run([cli, str(path)], input=lines.encode(), check=True)


def escaped(text: str) -> str:
    return text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def checksum(field: str) -> int:
    plain = re.sub(r"<[^>]*>", "", field).replace("&lt;", "<").replace("&gt;", ">").replace("&quot;", '"')
    return int(hashlib.sha1(plain.replace("&amp;", "&").encode()).hexdigest()[:8], 16)


def read_collection(path: Path, folder: Path) -> sqlite3.Connection:
    with zipfile.ZipFile(path) as z:
        assert z.testzip() is None, "a damaged entry"
        assert sorted(z.namelist()) == ["collection.anki2", "media"], z.namelist()
        assert json.loads(z.read("media")) == {}
        assert all(i.compress_type == zipfile.ZIP_STORED for i in z.infolist())
        target = folder / (path.stem + ".anki2")
        target.write_bytes(z.read("collection.anki2"))
    return sqlite3.connect(target)


def check_python(path: Path, folder: Path, words: list) -> None:
    db = read_collection(path, folder)
    assert db.execute("PRAGMA integrity_check").fetchone()[0] == "ok"
    ver, models, decks, dconf, conf = db.execute("SELECT ver, models, decks, dconf, conf FROM col").fetchone()
    assert ver == 11
    model = next(iter(json.loads(models).values()))
    assert model["name"] == "KaiJisho" and [f["name"] for f in model["flds"]] == ["Word", "Reading", "Meaning"]
    assert {d["name"] for d in json.loads(decks).values()} == {"Default", "KaiJisho"}
    assert json.loads(dconf)["1"]["new"]["perDay"] == 20 and json.loads(conf)["curModel"] == model["id"]
    notes = db.execute("SELECT id, guid, mid, tags, flds, sfld, csum FROM notes ORDER BY id").fetchall()
    assert len(notes) == len(words)
    for (nid, guid, mid, tags, flds, sfld, csum), (entry, word, reading, meaning) in zip(notes, words):
        assert guid == f"kaijisho-{entry}" and mid == model["id"] and tags == " kaijisho "
        assert flds == "\x1f".join(escaped(f) for f in (word, reading, meaning)), flds
        assert sfld == word and csum == checksum(escaped(word))
    cards = db.execute("SELECT nid, ord, type, queue, due FROM cards ORDER BY due").fetchall()
    assert [c[0] for c in cards] == [n[0] for n in notes] and all(c[1:4] == (0, 0, 0) for c in cards)
    assert db.execute("SELECT count(*) FROM revlog").fetchone()[0] == 0
    db.close()


def check_anki(paths: list) -> None:
    from anki.collection import Collection, ImportAnkiPackageRequest  # noqa: PLC0415

    with tempfile.TemporaryDirectory() as folder:
        col = Collection(str(Path(folder) / "collection.anki2"))
        try:
            for path in paths + paths[:1]:  # The first twice: its notes aren't repeated.
                col.import_anki_package(ImportAnkiPackageRequest(package_path=str(path)))
            nids = col.find_notes("tag:kaijisho")
            words = {col.get_note(n)["Word"]: col.get_note(n) for n in nids}
            assert len(nids) == len(words), "a note repeated"
            assert words["ラーメン"]["Meaning"] == escaped("ramen <noodles> & soup")
            assert words["食べる"]["Reading"] == "たべる" and words["食べる"].note_type()["name"] == "KaiJisho"
            deck = col.decks.by_name("KaiJisho")
            assert deck and len(col.find_cards(f"did:{deck['id']}")) == len(nids)
            card = col.get_card(col.find_cards("Word:食べる")[0])
            assert "食べる" in card.question() and "to eat" in card.answer()
            print(f"anki: {len(paths)} decks imported, {len(nids)} notes, none repeated")
        finally:
            col.close()


def main() -> int:
    if sys.argv[1] == "--anki":
        check_anki([Path(p) for p in sys.argv[2:]])
        return 0
    cli, folder = sys.argv[1], Path(sys.argv[2])
    folder.mkdir(parents=True, exist_ok=True)
    for old in folder.glob("*"):
        old.unlink()
    small, big = folder / "small.apkg", folder / "big.apkg"
    write(cli, small, WORDS)
    check_python(small, folder, WORDS)
    many = [(2000000 + i, f"語{i}", f"ご{i}", f"word {i} & <more>") for i in range(5000)]
    write(cli, big, many)
    check_python(big, folder, many)
    assert subprocess.run([cli, str(small)], input=b"", check=False).returncode == 1, "written over"
    print(f"python: {small.stat().st_size} and {big.stat().st_size} bytes, read back")
    try:
        import anki  # noqa: F401, PLC0415
    except ImportError:
        print("anki: not installed here")
        return 0
    check_anki([small, big])
    return 0


if __name__ == "__main__":
    sys.exit(main())
