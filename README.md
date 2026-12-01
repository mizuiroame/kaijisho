# KaiDictionary

An offline Japanese dictionary for Nintendo Switch 2 homebrew. **In development, never released**: it runs on the PC's
preview and builds for the console; the data has to be copied by hand.

- **Search** in Japanese, romaji, English (and Spanish with its own data), also conjugated words: 食べさせられた finds 食べる.
- **Words** with their meanings, forms, references and example sentences, each with its author.
- **Kanji** by components or by reading, with their strokes drawn one by one and the words written with them.
- **Favorites** and **History**. In English and Spanish, by buttons and by touch.

It's an app of its own: it doesn't open other apps nor is opened by them. The dictionary isn't in the `.nro`: the
databases ([docs/data.md](docs/data.md)) go to `data` in the app's folder, as `sdmc:/switch/kaidictionary/data/`.

| Files | What they do |
|---|---|
| `tools/` | the converter that makes the databases, and what writes the generated files |
| `source/kd_*` | the core, without a screen: text, romaji, conjugations, databases, searches, kanji, the thread |
| `source/app*` | what the buttons and touches do |
| `source/ui*` | the screens |
| the rest of `source/` | shared by the Kai apps, from KaiCards |
| `sdtest/` | the test of the console's SD |

Build: `sh tools/build_nro.sh` (an image `kaidictionary-devkit`, the devkitPro one with libzstd and Mesa).
Tests, in `kaidictionary-host` (`docker build -t kaidictionary-host -f tests/Dockerfile.host .`):

    MEM=3g sh tools/run.sh make -C tests run      # unit tests, ASan and UBSan
    MEM=3g sh tools/run.sh make -C tests tsan     # the same, ThreadSanitizer
    MEM=3g sh tools/run.sh make -C tests pytest   # the converter
    MEM=3g sh tools/run.sh make -C tests real     # with the real databases
    MEM=3g sh tools/run.sh make -C tests perf     # times and reads
    MEM=3g sh tools/run.sh make -C tests fuzz     # damaged databases
    sh tools/preview.sh                           # every screen and control, with the real databases
    python -I tools/lang_check.py assets/lang_es.txt

AGPL-3.0-or-later; see [docs/legal.md](docs/legal.md) for the data and the rest.
