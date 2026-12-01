# KaiDictionary

An offline Japanese dictionary for Nintendo Switch 2 homebrew. **In development: there is no app yet**, only what it
will work with:

- `tools/`: the converter that makes the databases from JMdict, KANJIDIC2, RADKFILE/KRADFILE, KanjiVG and Tatoeba
  ([docs/data.md](docs/data.md)).
- `source/kd_*.c`: the core in plain C, without a screen: romaji, conjugations, searches in Japanese, English and
  Spanish, the word at a place of a text, kanji by reading or components, strokes, and the thread that runs it all.

| File | What it does |
|---|---|
| `kd_text` | UTF-8 and the key words are searched under |
| `kd_kana` | romaji to kana |
| `kd_deinflect` | conjugated words to dictionary forms (Yomitan's rules) |
| `kd_vfs`, `kd_db` | SQLite's files on the console; opening a database |
| `kd_reader`, `kd_entry`, `kd_kanji` | words, examples, kanji and drawings |
| `kd_search`, `kd_gloss` | the searches |
| `kd_worker` | the thread with the databases |

Tests, in a container (`docker build -t kaidictionary-host -f tests/Dockerfile.host .`):

    MEM=3g sh tools/run.sh make -C tests run      # unit tests, ASan and UBSan
    MEM=3g sh tools/run.sh make -C tests tsan     # the same, ThreadSanitizer
    MEM=3g sh tools/run.sh make -C tests pytest   # the converter
    MEM=3g sh tools/run.sh make -C tests real     # with the real databases
    MEM=3g sh tools/run.sh make -C tests perf     # times and reads
    MEM=3g sh tools/run.sh make -C tests fuzz     # damaged databases

AGPL-3.0-or-later; see [docs/legal.md](docs/legal.md) for the data and the rest.
