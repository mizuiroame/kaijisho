# Legal

KaiJisho is free software: you can redistribute it and/or modify it under the terms of the **GNU Affero General
Public License** as published by the Free Software Foundation, version 3 or (at your option) any later version. See
`LICENSE`. Copyright (c) 2026 Mizuiro.

## Not affiliated

KaiJisho is not made by, endorsed by, or affiliated with the Electronic Dictionary Research and Development Group,
Tatoeba, KanjiVG, Yomitan, or Nintendo. "Nintendo Switch" is Nintendo's trademark.

## The code

| Component | Use | License |
|---|---|---|
| Yomitan 26.11.25.0 | `source/kd_rules_table.h` is its deinflection rules converted, and `source/kd_deinflect.c` follows its engine; `tests/yomitan_cases.tsv` is its tests | GPL-3.0-or-later (`third_party/Yomitan-GPL-3.0.txt`) |
| KaiCards (Mizuiro) | `source/kd_vfs.c`, `source/applog.c`, the update check (`source/update*.c`, `net.c`, `app_update.c`) and the shared screens, text, touch and drawing | AGPL-3.0-or-later |
| Noto Sans | The text of the app | SIL OFL 1.1 (`NotoSans-OFL.txt`) |
| stb_image, stb_truetype | Pictures, fonts | Public domain / MIT (in the files) |
| libnx, libounce | The console | ISC (`libnx-ISC.txt`, `libounce-ISC.txt`) |
| Mesa | GPU drawing | MIT (`Mesa-MIT.txt`, `Mesa-license.rst`) |
| SQLite 3.54.1 | The databases | Public domain (`SQLite-public-domain.txt`) |
| Zstandard | The records | BSD (`zstd-BSD.txt`) |
| curl | The update check | curl (`curl-LICENSE.txt`) |
| Jansson | GitHub's answer about the latest version | MIT (`Jansson-MIT.txt`) |
| zlib | Used by curl | zlib (`zlib-LICENSE.txt`) |
| Unicode 14 data | `source/kd_nfkc_table.h` is made from it | Unicode License V3 (`Unicode-V3.txt`) |

The app's icon (`icon.jpg`, `docs/icons/`) is drawn by `tools/make_icon.py`; its kanji is Yuji Mai's (Kinuta Font
Factory, SIL OFL 1.1, `third_party/Yuji-OFL.txt`), as a picture: the font isn't in the app.

## The data

The databases are separate files, under **CC BY-SA 4.0**:

- **JMdict, KANJIDIC2, RADKFILE/KRADFILE**: property of the Electronic Dictionary Research and
  Development Group, used in conformance with the Group's licence, CC BY-SA 4.0:
  https://www.edrdg.org/edrdg/licence.html, https://www.edrdg.org/wiki/index.php/JMdict-EDICT_Dictionary_Project,
  https://www.edrdg.org/wiki/index.php/KANJIDIC_Project. The licence asks for a procedure to update the data regularly
  and for an acknowledgement on a screen of the app's menu.
- **JMnedict** (proper names, the optional `kd2-names-DATE.db`): also the property of the Electronic Dictionary
  Research and Development Group, used in conformance with the same licence, CC BY-SA 4.0:
  https://www.edrdg.org/enamdict/enamdict_doc.html. Acknowledged in About > Sources with the others. The order the names
  are shown in is worked out from JMnedict alone (docs/data.md): no other list of names or frequencies is used.
- **KanjiVG**: (c) Ulrich Apel, CC BY-SA 3.0, https://kanjivg.tagaini.net. Converted: only the curves of the strokes.
- **JLPT levels**: estimates, since no list has been official from 2010 on. They are those of Jonathan Waller's JLPT Resources
  (http://www.tanos.co.uk/jlpt/): "Everything on this site (that I'm not selling), is licenced under Creative Commons
  'BY'" (http://www.tanos.co.uk/jlpt/sharing/, read in the Internet Archive). Words: matched with JMdict by
  yomitan-jlpt-vocab, CC BY-SA 4.0, https://github.com/stephenmk/yomitan-jlpt-vocab. Kanji: Waller's lists as they're
  kept, unchanged, by OpenJLPT, https://github.com/evanclan/OpenJLPT.
- **Tatoeba**: example sentences and their translations (English, Spanish, German, French, Italian, Portuguese,
  Korean, Chinese), CC BY 2.0 FR, https://tatoeba.org, each with its author and number, which the app
  must show with it. Which word each belongs to comes from JMdict's example file.

Each database says this in its `meta` table (`license`), the app in Settings > About > Sources, and the zip of a
release has the full texts (`tools/make_release.py`): CC BY-SA 4.0, CC BY-SA 3.0, CC BY 2.0 FR and EDRDG's licence.
The `.zst` files the app downloads are the same databases without the zip: their credits and licenses are in the app
(About > Sources, with the license's address) and in each database's `meta`, so they don't depend on files on the card.

EDRDG's licence asks for a procedure to update the data: see "The data, and keeping it up to date" in the README.

## Meanings in other languages

The meanings are in English only. JMdict's glosses in other languages (of KaiJisho's languages: German, French and
Spanish) and KANJIDIC2's meanings in French, Spanish and Portuguese come from other compilers (EDRDG: "covered by
separate copyright held by the compilers"). No permission for an app is written anywhere we know, so none is published
or shown. `tools/build_db.py` can still make a Spanish package for a local test (`kd2-spanish-DATE.db`, marked "NOT
FOR DISTRIBUTION"); the app doesn't open it. The example sentences in other languages are Tatoeba's, under its own
license (above).
