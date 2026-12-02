# KaiJisho

An offline Japanese dictionary for Switch 2 homebrew under [kaiHEN](https://github.com/ouncebrew/kaihen), a sibling of
KaiPlayer, KaiRadio, KaiVideo, KaiReader and KaiCards. 辞書 (*jisho*) is Japanese for dictionary.

![A word's page: how it's written, its kanji, its meanings and an example with its author](docs/screenshots/word.png)

| Search | Kanji |
|---|---|
| ![A conjugated word and the dictionary form it comes from](docs/screenshots/search.png) | ![A kanji drawn stroke by stroke on manuscript paper, with its readings and words](docs/screenshots/kanji.png) |

## What it does

- **Search** more than 219,000 entries in Japanese (kanji or kana), in romaji (`taberu`, `kōhī`, `koohii`) or by their
  English meaning, the likeliest words first.
- **Conjugated words** lead to their dictionary form, with the steps between: 食べさせられた is 食べる, causative, passive, past.
- **Words**: every form and reading with its marks, the meanings with their parts of speech, fields and notes, references
  to other words, and example sentences, each with its author and a translation in your language when Tatoeba has one
  (English otherwise).
- **Kanji** by writing them (with a finger, or the left stick as a pen), by their components or by a reading,
  with meanings, readings, school grade and frequency, their strokes drawn one by one, and the words written with them.
- **Proper names** (JMnedict), an optional download in Settings > Data: names of people and places, shown after the
  words of a search and marked as names.
- **JLPT levels** (N5 to N1) of words and kanji, as estimates: there have been no official lists since 2010.
- **Favorites and history**, kept on the SD card; the favorites can be saved as a deck (`.apkg`) that KaiCards and
  Anki open, or as a text file that Anki imports.
- The app in **9 languages**: English, Español, Deutsch, Français, Italiano, Português, 日本語, 한국어 and 中文 (Settings >
  Display > Language; English by default). **The meanings are in English in every language**: JMdict's glosses in
  other languages have owners of their own and no permission for an app ([docs/legal.md](docs/legal.md)). The example
  sentences come in your language when Tatoeba has them.
- By buttons and by touch (the right stick does what the d-pad does, or pages a list and scrolls a page), 1080p and
  sharper on a 4K TV.

It's an app of its own: **nothing you look up leaves the console**. The only thing it sends is a question to GitHub, at
most once a day, whether there's a newer KaiJisho or dictionary (Settings > About > Look for new versions turns it off),
and, when you ask for them, the dictionary's files from this repository's releases (SECURITY.md says how they're checked).

## Updates

Settings > About > New version says whether there's a newer KaiJisho. Installed with Brewstore
(`sdmc:/brewstore/apps/kaijisho/`), Brewstore updates it, with its data. Copied by hand to `sdmc:/switch/`, A installs
the new `KaiJisho.nro` in place of this one (never any other file), after checking its SHA-256 against GitHub's; it
runs from the next start. A version that needs dictionary files of another format isn't installed from the app, so
that it never leaves you with an app that can't open its data: get the new `KaiJisho.nro` from GitHub, and it then
downloads its own dictionary; this version keeps working until then.

## What it doesn't do (yet)

- Pitch accents.
- Quizzes: the favorites go to KaiCards or Anki for that.
- Meanings in other languages than English: JMdict's German, French, Spanish and other glosses, and KANJIDIC2's
  French, Spanish and Portuguese meanings, have their own owners, and no permission for an app is known.

## Install

From the [latest release](https://github.com/mizuiroame/kaijisho/releases/latest):

1. Copy `KaiJisho.nro` to `sdmc:/switch/kaijisho/`.
2. Open KaiJisho from hbmenu. Without a dictionary it offers to download it: A gets the release's `kd2-core-DATE.db.zst`
   (the dictionary) and `kd2-examples-DATE.db.zst` (the example sentences), checks them against GitHub's SHA-256 and
   unpacks them into `sdmc:/switch/kaijisho/data/`; B stops it. It needs the console's internet connection and about
   60 MB free.
3. Or, without the network: unzip `kaijisho-data2-DATE.zip` into `sdmc:/switch/`, so that the files are in
   `sdmc:/switch/kaijisho/data/`: `kd2-core-DATE.db` and `kd2-examples-DATE.db` (it works without the second one).
   `KaiJisho-with-data.zip` has the `.nro` and the data together (as Brewstore installs it).
4. Y opens the keyboard.

From 0.2.0: replace the `.nro` (or let Settings > About install it). 0.2.0's data still works; unzip the new zip over it
to get example sentences in the app's language too.

From 0.1.0: replace the `.nro` and unzip the new data, which 0.2.0 and later need. The old `kd-*.db` files can then be
deleted.

The `data` folder is always next to `config`, in the app's own folder: with the `.nro` in `sdmc:/brewstore/apps/kaijisho/`
it's `sdmc:/brewstore/apps/kaijisho/data/`. Settings > Data says which one, and what's in it. Don't take the microSD card
out while kaiHEN is running.

## The data, and keeping it up to date

The dictionary isn't part of the `.nro`. The databases are made from JMdict, KANJIDIC2, RADKFILE/KRADFILE, KanjiVG and
Tatoeba, the optional proper names from JMnedict ([docs/data.md](docs/data.md)), and are under CC BY-SA 4.0; Settings >
About > Sources credits them, and the zip has their license texts.

JMdict changes every day, and its licence asks for a way to update it. The files carry the date of the JMdict they were
made from. New ones come as a new data zip in this repository's releases: with each version of KaiJisho, and in between
when there's been time to make one; there is no automatic service. Settings > Data > Look for new data asks for them,
and Download puts them in place of the old ones (the daily look for a new version also says when there are newer
ones). By hand: replace the old files with the new ones and choose Settings > Data > Look again (the newest date is
used). Anyone can also make them from the day's sources with
`tools/build_db.py`.

## Building

With [ounce-devkit](https://github.com/ouncebrew/ounce-devkit)'s Docker image and devkitPro's curl, Jansson and
mbedTLS for the Switch (the `kaijisho-devkit` image has them, as KaiCards'):

    DEVKIT=kaijisho-devkit sh tools/build_nro.sh        # KaiJisho.nro

Tests, in the image of `tests/Dockerfile.host`:

    docker build -t kaijisho-host -f tests/Dockerfile.host .
    sh tools/run.sh make -C tests pytest                  # the converter
    MEM=3g sh tools/run.sh make -C tests run              # unit tests, ASan and UBSan
    MEM=3g sh tools/run.sh make -C tests tsan             # the same, ThreadSanitizer
    MEM=3g sh tools/run.sh make -C tests fuzz             # damaged databases
    for l in es de fr it pt ja ko zh; do python3 tools/lang_check.py assets/lang_$l.txt; done

With the sources downloaded (docs/data.md): `make -C tests real` and `perf`, and `sh tools/preview.sh`, which draws every
screen in the nine languages, tries every control and fails on a text that doesn't fit (`PREVIEW_LANG=de` for one).

| Files | What they do |
|---|---|
| `tools/` | the converter that makes the databases, and what writes the generated files |
| `source/kd_*` | the core, without a screen: text, romaji, conjugations, databases, searches, kanji, the thread |
| `source/app*`, `source/ui*` | what the buttons and touches do, and the screens |
| the rest of `source/` | shared by the Kai apps |
| `sdtest/` | a test of how fast the console's SD is for this |

## License

KaiJisho is free software under the **GNU Affero General Public License 3.0 or later** (`LICENSE`). Copyright (c) 2026
Mizuiro. See [docs/legal.md](docs/legal.md) for the data, every component and their licenses. Not affiliated with any of
their makers, nor with Nintendo.
