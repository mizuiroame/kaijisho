#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Writes source/kd_nfkc_table.h: NFKC of the single characters a Japanese text can have.

    python3 -I tools/make_norm_table.py > source/kd_nfkc_table.h"""
import unicodedata

RANGES = [(0x00A0, 0x04FF), (0x2000, 0x2FFF), (0x3000, 0x33FF), (0xF900, 0xFAFF), (0xFE00, 0xFE4F),
          (0xFF00, 0xFFEF), (0x2F800, 0x2FA1F)]
DAKUTEN, HANDAKUTEN = "゙", "゚"


def literal(text: str) -> str:
    return '"' + "".join(f"\\{b:03o}" for b in text.encode("utf-8")) + '"'


def composed_pairs() -> list[tuple[str, str, str]]:
    pairs = []
    for cp in range(0x3041, 0x30FF):
        for mark in (DAKUTEN, HANDAKUTEN):
            both = unicodedata.normalize("NFC", chr(cp) + mark)
            if len(both) == 1:
                pairs.append((chr(cp), mark, both))
    return pairs


def main() -> None:
    print("// Made by tools/make_norm_table.py from Unicode", unicodedata.unidata_version, "- don't edit.")
    print("#pragma once\n\n#include <stdint.h>\n")
    print("typedef struct {\n    uint32_t cp;\n    const char *text;\n} KdNfkc;\n")
    print("static const KdNfkc KD_NFKC[] = {")
    for first, last in RANGES:
        for cp in range(first, last + 1):
            mapped = unicodedata.normalize("NFKC", chr(cp))
            if mapped != chr(cp):
                print(f"    {{0x{cp:X}, {literal(mapped)}}},")
    print("};\n")
    print("typedef struct {\n    uint16_t base, mark, both;\n} KdComposed;\n")
    print("static const KdComposed KD_COMPOSED[] = {")
    for base, mark, both in composed_pairs():
        print(f"    {{0x{ord(base):X}, 0x{ord(mark):X}, 0x{ord(both):X}}},")
    print("};")


if __name__ == "__main__":
    main()
