# The data

KaiJisho's `.nro` has no dictionary: the databases are separate files, made by `tools/build_db.py` from the
official sources. Each download goes to a folder of its own, `data/dl/<folder>/` (out of git):

| Folder | File | From |
|---|---|---|
| `JMdict_e` | `JMdict_e.gz` | https://www.edrdg.org/pub/Nihongo/ |
| `JMdict_e_examp` | `JMdict_e_examp.gz` | the same |
| `JMdict` | `JMdict.gz` (only for the Spanish package) | the same |
| `JMnedict` | `JMnedict.xml.gz` (only for the names package) | the same |
| `kanjidic2` | `kanjidic2.xml.gz` | the same |
| `kradzip` | `kradzip.zip` | the same |
| `kanjivg` | `kanjivg.xml.gz` | a release of https://github.com/KanjiVG/kanjivg |
| `tatoeba_jpn`, `tatoeba_eng`, `tatoeba_spa`, `tatoeba_deu`, `tatoeba_fra`, `tatoeba_ita`, `tatoeba_por`, `tatoeba_kor`, `tatoeba_cmn` | `*_sentences_detailed.tsv.bz2` | https://downloads.tatoeba.org/exports/per_language/ (`<lang>/<lang>_sentences_detailed.tsv.bz2`) |
| `tatoeba_jpn_eng`, `tatoeba_jpn_spa`, `tatoeba_jpn_deu`, `tatoeba_jpn_fra`, `tatoeba_jpn_ita`, `tatoeba_jpn_por`, `tatoeba_jpn_kor`, `tatoeba_jpn_cmn` | `jpn-*_links.tsv.bz2` | the same (`jpn/jpn-<lang>_links.tsv.bz2`) |
| `jlpt_words` | `n1.csv` to `n5.csv` | `original_data/` of https://github.com/stephenmk/yomitan-jlpt-vocab (commit b062d4e) |
| `waller_kanji` | `kanji-eng-n1.json` to `kanji-eng-n5.json` | `sources/waller/` of https://github.com/evanclan/OpenJLPT (commit 0d1d341) |
| `licenses` | `CC-BY-SA-4.0.txt`, `CC-BY-SA-3.0.txt`, `CC-BY-2.0-FR.html` (only for a release) | https://creativecommons.org/licenses/ (`by-sa/4.0/legalcode.txt`, `by-sa/3.0/legalcode.txt`, `by/2.0/fr/legalcode.fr`) |
| `edrdg_licence` | `licence.html` (only for a release) | https://www.edrdg.org/edrdg/licence.html |
| `yomitan_rules`, `yomitan_tests` | `japanese-transforms.js`, `japanese-transforms.test.js` | https://github.com/yomidevs/yomitan |

`ftp.edrdg.org` has a certificate for another name; `www.edrdg.org/pub/Nihongo/` has the same files with a good one.
The sources are read as data: the XML's DOCTYPE is never given to a parser by the converter, and Yomitan's JavaScript is
never run.

    docker build -t kaijisho-host -f tests/Dockerfile.host .
    sh tools/run.sh python3 -I tools/build_db.py data/dl data/out
    sh tools/run.sh python3 -I tools/check_db.py data/dl data/out/kd2-core-DATE.db
    sh tools/run.sh python3 -I tools/make_release.py data/out DATE data/dl KaiJisho.nro release

`make_release.py` writes the `.nro`, the data zip, each database alone as `kd2-<package>-DATE.db.zst` (zstd, level
19, with the database's size and a checksum in the frame: the app downloads these) and `SHA256SUMS`. Upload them all
to the release: GitHub's list of its files, with each one's SHA-256, is what the app reads; the names must stay as
they are. `KaiJisho-with-data.zip` (Brewstore) comes from `tools/make_with_data.py`.

The same sources give the same files. A mark, entity or element the converter doesn't know stops it. `check_db.py`
shares no code with the converter: it reads the XML again and compares every entry, form, gloss, kanji and stroke.

## The files

`kd2-` is the format (2); 0.1.0's files, of the first one, have no number, so both can be in a folder: each version takes
the newest that it can use.

SQLite, 4 KB pages, `application_id` "KDIC", `user_version` the format (the app refuses a greater one). Opened only to
read, as immutable. `meta` has the package, the JMdict's date, the license, the SHA-256 of the sources and zstd's
dictionaries.

`kd2-core-DATE.db`
- `tag(id, kind, code, name)`: JMdict's entities.
- `entry(id, rank, body)`: a word; body is a packed record (`tools/kdb/codec.py`) in zstd with a shared dictionary.
- `form(norm, entry, kind, flags, rank)`: each way of writing it, by its key (`tools/kdb/norm.py`: NFKC, hiragana, the
  long mark as its vowel). Flags: common, search only, irregular, katakana, conjugation classes.
- `prefix_top`: the first 100 words of the short prefixes with more than 400.
- `gloss_en`: FTS5 without contents; one row for each gloss. The row number is cost, entry and gloss, so the matches
  come from the best to the worst and reading nothing else.
- `kanji`, `kanji_reading`, `kanji_word`, `component`, `strokes` (KanjiVG's curves, in hundredths of its unit).

`kd2-examples-DATE.db`: `example` (Japanese, English and Spanish, each with its Tatoeba number and author),
`example_entry` (which word and sense) and `translation` (the same sentence in German, French, Italian, Portuguese,
Korean and Chinese, by the app's language id, `de` to `zh`; packed with a dictionary of its own, `zdict_translation`).
A sentence without a known author is left out; of several translations, the oldest on Tatoeba with an author is kept.
The app shows the translation in its own language, or the English one when Tatoeba has none. KaiJisho 0.2.0 doesn't
look at `translation`, so a file with it still works there, and 0.3.0 reads 0.2.0's file (English and Spanish only).
Tatoeba's Chinese (`cmn`) is in simplified and traditional characters, as each author wrote it.

With the sources of 2026-12-01 (Tatoeba's languages besides Japanese and English downloaded the same day): 9,233
sentences in 11,702 examples; English for 7,718 of them, Spanish 1,317, German 1,990, French 1,841, Chinese 614, Italian
220, Portuguese 218 and Korean 86. The file grew from 1,163,264 to 1,523,712 bytes.

`kd2-names-DATE.db` (optional; its date is JMnedict's): `name_type(id, code, name)` (JMnedict's name types, each a
bit), `name(id, head, reading, types, trans)` (the first written form, or the first reading when there's none; its
reading only when the head has kanji; the types' bits; the translations, "; " between them) and `name_form(norm, name)`
(each written form and reading by its key, as `form`). The app looks a Japanese or romaji search up in it too and shows
up to 20 names after the words, marked as names; they have no page and can't be favorites. Romaji is also read with
the long vowels Hepburn leaves out of names ("sato" finds さとう, "tokyo" とうきょう), and the names of all its readings
come in one order.

The names are numbered from 5,000,000 (never a JMdict word's number) the most used first, and the app lists them by
number (`meta` says `name_order` `used`; the files of 1.0.0 had JMnedict's numbers, and the same app reads both).
JMnedict has no frequencies, and we found no source of them that can be shipped under CC BY-SA 4.0 (below), so
`tools/kdb/name_rank.py` works the order out of JMnedict itself: a name comes as early as the times its writing and
reading are a part of a person's full name, where both parts are names of their own (田中角栄 たなかかくえい is 田中
たなか and 角栄 かくえい), or the start of another name with kanji (東京駅 starts with 東京 とうきょう). Ties go to
the names JMnedict marks as well known (`re_pri` "spec1"), then to those with kanji, then to JMnedict's order. With the
JMnedict of 2026-12-03: "tanaka" gives 田中 first (it was the 8th, after タナカ, 他中, 多中...), "sato" 佐藤, "kato"
加藤, "tokyo" 東京, "akira" 明; `tests/golden.tsv` (`nm`) has more. `make -C tests names-perf` measures the searches:
the app reads only a key's first names (by number), 28.5 pages a search on average (the most 66) where 1.0.0 read
56.8 (the most 243). It knows nothing of names that aren't in full
names nor in other names: the newest given names (はると, 陽翔...) keep JMnedict's order.

Sources of name frequencies that were looked at and left out (2026-12-03): the surname counts of 名字由来net
(myoji-yurai.net, all rights reserved; also the source of the counts in the MIT-licensed `japanese-personal-name-dataset`
package, whose license doesn't cover them), NINJAL's BCCWJ word lists (a research license; can't be redistributed),
CJKI's name databases (sold), and baby-name rankings (Meiji Yasuda's, copyrighted). Wikidata is CC0 and could give
how many people with an article have each name, which is what JMnedict's own full names already give. It isn't in the data zip:
only the loose `kd2-names-DATE.db.zst`, which Settings > Data > Proper names downloads when asked, and the app then
keeps up to date with the rest.

`kd2-spanish-DATE.db`: Spanish glosses of JMdict and meanings of KANJIDIC2. **Not for distribution** (docs/legal.md).

## What isn't used

Of KANJIDIC2, the codes of third parties (SKIP, Four Corner, De Roo, Spahn and Hadamitzky), pinyin and Korean, and
the numbers in other dictionaries. Pitch accents aren't included; names (JMnedict) are a package of their own. JMdict
NG, the new format, isn't read yet: the converter stops with a message.
