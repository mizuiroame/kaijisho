# SPDX-License-Identifier: AGPL-3.0-or-later
"""Writes the databases. The same data gives the same file: rows go in sorted order, with no times."""
import sqlite3
from collections.abc import Iterable, Sequence
from pathlib import Path

import zstandard

FORMAT = 1                       # The app refuses a greater one (KD_FORMAT in source/kd_db.h).
APPLICATION_ID = 0x4B444943      # "KDIC"
PAGE_SIZE = 4096
ZSTD_LEVEL = 19
ZSTD_DICT_SIZE = 112 * 1024
ZSTD_SAMPLES = 20000
MIN_SAMPLES = 500

META = "CREATE TABLE meta(key TEXT PRIMARY KEY, value) WITHOUT ROWID"
GLOSS_FTS = ("CREATE VIRTUAL TABLE {0} USING fts5(text, content='', columnsize=0, detail=none, "
             "tokenize='unicode61 remove_diacritics 2', prefix='2 3')")
GLOSS_REF = "CREATE TABLE {0}_ref(id INTEGER PRIMARY KEY, entry INTEGER NOT NULL)"


class Compressor:
    """zstd with a dictionary trained on the records themselves (kept in meta)."""

    def __init__(self, records: Sequence[bytes]) -> None:
        self.dictionary = b""
        if len(records) >= MIN_SAMPLES:
            step = max(1, len(records) // ZSTD_SAMPLES)
            trained = zstandard.train_dictionary(ZSTD_DICT_SIZE, list(records[::step]), level=ZSTD_LEVEL)
            self.dictionary = trained.as_bytes()
        options = {"level": ZSTD_LEVEL, "write_checksum": False, "write_content_size": True, "write_dict_id": False}
        if self.dictionary:
            options["dict_data"] = zstandard.ZstdCompressionDict(self.dictionary)
        self._compressor = zstandard.ZstdCompressor(**options)

    def pack(self, record: bytes) -> bytes:
        return self._compressor.compress(record)


class Database:
    def __init__(self, path: Path, schema: Iterable[str]) -> None:
        path.unlink(missing_ok=True)
        self.path = path
        self.db = sqlite3.connect(path, isolation_level=None)
        for pragma in (f"page_size={PAGE_SIZE}", "journal_mode=OFF", "synchronous=OFF", "cache_size=-200000",
                       f"application_id={APPLICATION_ID}", f"user_version={FORMAT}"):
            self.db.execute(f"PRAGMA {pragma}")
        for statement in (META, *schema):
            self.db.execute(statement)
        self.db.execute("BEGIN")

    def rows(self, table: str, rows: Sequence[Sequence]) -> int:
        if rows:
            marks = ",".join("?" * len(rows[0]))
            self.db.executemany(f"INSERT INTO {table} VALUES({marks})", rows)
        return len(rows)

    def glosses(self, table: str, glosses: list) -> None:
        """glosses: gloss.Gloss, sorted from the best to the worst."""
        numbered = list(enumerate(glosses, 1))
        self.db.executemany(f"INSERT INTO {table}(rowid, text) VALUES(?,?)", ((i, g.text) for i, g in numbered))
        self.db.executemany(f"INSERT INTO {table}_ref VALUES(?,?)", ((i, g.entry) for i, g in numbered))
        self.db.execute(f"INSERT INTO {table}({table}) VALUES('optimize')")

    def finish(self, meta: dict[str, str | int | bytes]) -> None:
        self.rows("meta", sorted(meta.items()))
        self.db.execute("COMMIT")
        self.db.execute("VACUUM")
        problems = self.db.execute("PRAGMA integrity_check").fetchall()
        self.db.close()
        if problems != [("ok",)]:
            raise RuntimeError(f"integrity_check: {problems[:3]}")
