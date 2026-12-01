#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Converts Yomitan's deinflection rules (read as text, never run) to a C table, and its test cases to a list:

    python3 -I tools/make_rules.py rules japanese-transforms.js TAG > source/kd_rules_table.h
    python3 -I tools/make_rules.py cases japanese-transforms.test.js TAG > tests/yomitan_cases.tsv

Any line it doesn't know stops it."""
import re
import sys
from collections.abc import Iterator
from pathlib import Path
from typing import NamedTuple

sys.path.insert(0, str(Path(__file__).resolve().parent))

from kdb import DataError  # noqa: E402
from kdb.norm import normalize  # noqa: E402

NOTICE = """Deinflection rules of Yomitan {0} (https://github.com/yomidevs/yomitan),
Copyright (C) 2024-2026 Yomitan Authors, GPL-3.0-or-later (third_party/Yomitan-GPL-3.0.txt).
Converted by tools/make_rules.py: the words are in the dictionary's key form (kdb/norm.py)."""
LIST = r"\[((?:'[^']*'(?:, )?)*)\]"
SUFFIX = re.compile(r"suffixInflection\('([^']*)', '([^']*)', " + LIST + ", " + LIST + r"\),$")
IRREGULAR = re.compile(r"\.\.\.irregularVerbSuffixInflections\('([^']*)', " + LIST + ", " + LIST + r"\),$")
HONORIFIC = re.compile(r"\.\.\.specialHonorificMasuInflections\(" + LIST + ", " + LIST + r"\),$")
TRANSFORM = re.compile(r"        '?([^']+?)'?: \{$")
CASE = re.compile(r"\{term: '([^']*)', +source: '([^']*)', +rule: ('[^']*'|null), +reasons: (\[[^\]]*\]|null)\},?$")


class Rule(NamedTuple):
    transform: str
    inflected: str
    base: str
    conditions_in: tuple[str, ...]
    conditions_out: tuple[str, ...]
    whole: bool


def names(text: str) -> tuple[str, ...]:
    return tuple(re.findall(r"'([^']*)'", text))


def constant(source: str, name: str) -> list[str]:
    found = re.search(rf"const {name} = \[(.*?)\];", source, re.S)
    return re.findall(r"'([^']*)'", found[1])


def parse_conditions(source: str) -> dict[str, int]:
    """name -> bits: one bit for each condition without sub-conditions."""
    block = re.search(r"^const conditions = \{\n(.*?)^\};", source, re.S | re.M)[1]
    items = re.findall(r"^    '([^']+)': \{\n(.*?)^    \},", block, re.S | re.M)
    subs = {}
    for name, body in items:
        found = re.search(r"subConditions: \[([^\]]*)\]", body)
        subs[name] = names(found[1]) if found else ()
    bits = {name: 1 << i for i, name in enumerate(n for n in subs if not subs[n])}

    def value(name: str) -> int:
        return bits[name] if name in bits else sum(value(s) for s in subs[name])

    return {name: value(name) for name in subs}


def helper_rules(source: str, transform: str, line: str) -> list[Rule] | None:
    if found := IRREGULAR.match(line):
        suffix, inside, outside = found[1], names(found[2]), names(found[3])
        fu = re.search(r"const fuVerbTeConjugations = \[\n(.*?)\n\];", source, re.S)[1]
        pairs = [(v[0] + "っ" + suffix, v) for v in constant(source, "ikuVerbs")]
        pairs += [(v + suffix, v) for v in constant(source, "godanUSpecialVerbs")]
        pairs += [(root + suffix, v) for v, root in re.findall(r"\['([^']*)', '([^']*)'\]", fu)]
        return [Rule(transform, a, b, inside, outside, False) for a, b in pairs]
    if found := HONORIFIC.match(line):
        verbs = constant(source, "specialHonorificMasuVerbs")
        return [Rule(transform, v[:-1] + "います", v, names(found[1]), names(found[2]), True) for v in verbs]
    return None


def check_helpers(source: str) -> None:
    """The helpers are written again here, so they must be the ones that were read."""
    for text in ("`${verb[0]}っ${suffix}`, verb,", "`${verb}${suffix}`, verb,", "`${teRoot}${suffix}`, verb,",
                 "wholeWordInflection(`${verb.slice(0, -1)}います`, verb,"):
        if text not in source:
            raise DataError(f"a helper changed: {text}")


def parse_rules(source: str) -> list[Rule]:
    check_helpers(source)
    rules: list[Rule] = []
    transform, inside = "", False
    for line in source[source.index("    transforms: {"):].splitlines()[1:]:
        text = re.sub(r"\s+//.*$", "", line.strip())
        if found := TRANSFORM.match(line):
            transform = found[1]
        elif text == "rules: [":
            inside = True
        elif inside and text == "],":
            inside = False
        elif inside and text and not text.startswith("//"):
            if found := SUFFIX.match(text):
                rules.append(Rule(transform, found[1], found[2], names(found[3]), names(found[4]), False))
            elif more := helper_rules(source, transform, text):
                rules += more
            else:
                raise DataError(f"unknown rule: {text}")
    written = sum(1 for r in rules if not r.whole) - count_helpers(source)
    if source.count("suffixInflection('") != written:
        raise DataError("some rule was missed")
    return rules


def count_helpers(source: str) -> int:
    verbs = len(constant(source, "ikuVerbs")) + len(constant(source, "godanUSpecialVerbs")) + 3
    return verbs * source.count("...irregularVerbSuffixInflections(")


def quoted(text: str) -> str:
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def mask(conditions: dict[str, int], wanted: tuple[str, ...]) -> int:
    bits = 0
    for name in wanted:
        bits |= conditions[name]
    return bits


def write_rules(source: str, tag: str) -> None:
    conditions, rules = parse_conditions(source), parse_rules(source)
    transforms = list(dict.fromkeys(r.transform for r in rules))
    ordered = sorted(rules, key=lambda r: normalize(r.inflected)[-1])  # Stable: Yomitan's order inside each letter.
    print("// " + NOTICE.format(tag).replace("\n", "\n// "), "\n#pragma once\n\n#include <stdint.h>\n", sep="")
    for name, value in conditions.items():
        if re.fullmatch(r"[a-z0-9-]+", name):
            print(f"#define KD_COND_{name.upper().replace('-', '_')} 0x{value:X}u")
    print("\ntypedef struct {\n    const char *inflected, *base;\n    uint32_t in, out;\n"
          "    uint8_t transform, whole;\n} KdRule;\n")
    print("static const char *const KD_TRANSFORMS[] = {")
    for name in transforms:
        print(f"    {quoted(name)},")
    print("};\n\n// Sorted by the last letter of inflected.\nstatic const KdRule KD_RULES[] = {")
    for r in ordered:
        inside, outside = mask(conditions, r.conditions_in), mask(conditions, r.conditions_out)
        if not r.inflected:
            raise DataError(f"unexpected rule: {r}")
        print(f"    {{{quoted(normalize(r.inflected))}, {quoted(normalize(r.base) if r.base else '')}, "
              f"0x{inside:X}, 0x{outside:X}, {transforms.index(r.transform)}, {int(r.whole)}}},")
    print("};")


def cases(source: str) -> Iterator[tuple[str, str, str, str, str]]:
    valid = ""
    count = 0
    for line in source.splitlines():
        text = re.sub(r"\s+//.*$", "", line.strip())
        if found := re.match(r"valid: (true|false),$", text):
            valid = found[1]
        elif text.startswith("{term:"):
            found = CASE.match(text)
            if not found:
                raise DataError(f"unknown case: {text}")
            rule = "" if found[3] == "null" else found[3].strip("'")
            reasons = "*" if found[4] == "null" else "|".join(names(found[4]))
            count += 1
            yield valid, found[1], found[2], rule, reasons
    if count != source.count("{term:"):
        raise DataError("some case was missed")


def write_cases(source: str, tag: str) -> None:
    print("#", NOTICE.format(tag).replace("Deinflection rules", "Deinflection test cases").replace("\n", "\n# "))
    print("# valid, term, source, condition, transforms (from the dictionary form outwards; * = any)")
    for row in cases(source):
        print("\t".join(row))


def main() -> None:
    source = Path(sys.argv[2]).read_text(encoding="utf-8")
    sys.stdout.reconfigure(encoding="utf-8", newline="\n")
    {"rules": write_rules, "cases": write_cases}[sys.argv[1]](source, sys.argv[3])


if __name__ == "__main__":
    main()
