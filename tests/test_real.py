#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""The C core with the real databases, against another reading of the same data in Python:

    python3 -I test_real.py build/kd_cli ../data/dl ../data/out 20261201

 - the key of every form of JMdict;
 - exact searches of a sample of keys, and prefix searches, against the XML;
 - Yomitan's engine written again in Python: every form with its conjugations;
 - every entry, as the C reads it;
 - golden.tsv: queries with the answer written by hand."""
import random
import re
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "tools"))

import make_rules  # noqa: E402
from check_db import COMMON, Node, key, walk  # noqa: E402

SAMPLE = 4000
GOLDEN_TOP = 5


class Checker:
    def __init__(self, cli: Path, out: Path, date: str) -> None:
        self.command = [str(cli), str(out / f"kd2-core-{date}.db"), str(out / f"kd2-spanish-{date}.db")]
        names = sorted(out.glob("kd2-names-*.db"))
        if names:  # The newest: golden.tsv's "nm" lines need it.
            self.command.append(str(names[-1]))
        self.bad = 0

    def ask(self, name: str, texts: list[str]) -> list[str]:
        lines = "".join(f"{name}\t{t}\n" for t in texts)
        done = subprocess.run(self.command, input=lines.encode(), capture_output=True, check=True)
        answers = done.stdout.decode("utf-8").split("\n")[:-1]
        if len(answers) != len(texts):
            raise RuntimeError(f"{name}: {len(answers)} answers to {len(texts)}")
        return answers

    def compare(self, title: str, rows: list[tuple]) -> None:
        """rows: (query, got, expected)."""
        different = [r for r in rows if r[1] != r[2]]
        self.bad += len(different)
        print(f"{title}: {len(rows)}, different: {len(different)}")
        for query, got, expected in different[:20]:
            print(f"   {query}\n      got      {got}\n      expected {expected}")


def read_xml(path: Path) -> list[tuple]:
    """(id, [kanji], [kana], [(pos, misc, glosses)]), the names of the tags as expat gives them."""
    out = []

    def visit(node: Node) -> None:
        def forms(name: str, text: str, pri: str, inf: str) -> list[tuple]:
            return [(e.texts(text)[0], bool(COMMON & set(e.texts(pri))), e.texts(inf)) for e in node.all(name)]

        senses, pos = [], []
        for sense in node.all("sense"):
            pos = sense.texts("pos") or pos
            senses.append((pos, sense.texts("misc"), sense.texts("gloss")))
        out.append((int(node.texts("ent_seq")[0]), forms("k_ele", "keb", "ke_pri", "ke_inf"),
                    forms("r_ele", "reb", "re_pri", "re_inf"), senses))

    walk(path, "entry", visit)
    return out


def tag_codes(path: Path) -> dict[str, str]:
    import gzip
    with gzip.open(path, "rt", encoding="utf-8") as f:
        return {name: code for code, name in re.findall(r'<!ENTITY (\S+) "([^"]*)">', f.read(1 << 17))}


def check_keys(c: Checker, words: list[tuple]) -> dict[str, set]:
    keys: dict[str, set] = defaultdict(set)
    texts = sorted({f[0] for w in words for f in w[1] + w[2]})
    for word in words:
        for form in word[1] + word[2]:
            keys[key(form[0])].add(word[0])
    c.compare("keys of every form", [(t, g, key(t)) for t, g in zip(texts, c.ask("norm", texts))])
    return keys


def check_entries(c: Checker, words: list[tuple], codes: dict[str, str]) -> None:
    def form(f: tuple) -> str:
        return f[0] + ("*" if f[1] else "") + "|"

    def tags(names: list[str]) -> str:
        return "".join(codes[n] + "," for n in names) + "|"

    expected = ["".join(map(form, w[1])) + "/" + "".join(map(form, w[2]))
                + "".join("/" + tags(p) + tags(m) + "".join(g + "|" for g in gl) for p, m, gl in w[3]) for w in words]
    got = c.ask("entry", [str(w[0]) for w in words])
    c.compare("every entry as the C reads it", list(zip([w[0] for w in words], got, expected)))


def hits(answer: str, kind: str) -> list[int]:
    return [int(m[1]) for m in re.finditer(rf"(\d+){kind}\d+", answer)]


def check_searches(c: Checker, keys: dict[str, set], words: list[tuple]) -> None:
    sample = random.Random(2).sample(sorted(keys), SAMPLE)
    c.compare("exact searches", [(q, set(hits(a, "E")) if "STOPPED" not in a else a, keys[q])
                                 for q, a in zip(sample, c.ask("ja", sample)) if len(keys[q]) < 90])
    shown = defaultdict(set)
    for number, kanji, kana, _ in words:
        for text, _, inf in kanji + kana:
            if not any("search-only" in i for i in inf):
                shown[key(text)].add(number)
    ordered = sorted(shown)
    prefixes = sorted({k[:n] for k in random.Random(3).sample(ordered, SAMPLE // 4) for n in (1, 2, 3, 4)})
    by_prefix: dict[str, set] = defaultdict(set)
    wanted = set(prefixes)
    for k in ordered:
        for n in (1, 2, 3, 4):
            if len(k) >= n and k[:n] in wanted:
                by_prefix[k[:n]] |= shown[k]
    rows = []
    for q, a in zip(prefixes, c.ask("ja", prefixes)):
        everything = by_prefix[q] | keys.get(q, set())
        got = hits(a, "[EIP]")
        # Conjugated words aren't in the prefix's; with room for all, all must be there.
        prefixed = set(hits(a, "P"))
        complete = len(got) == 100 or (by_prefix[q] | keys.get(q, set())) <= set(got)
        rows.append((q, (prefixed <= everything, complete, len(got) == len(set(got))), (True, True, True)))
    c.compare("prefix searches", rows)


def transform(text: str, rules: list[tuple], conditions: dict[str, int]) -> list[tuple]:
    """Yomitan's LanguageTransformer.transform, again: (text, conditions, transforms, steps)."""
    results = [(text, 0, (), ())]
    for at, flags, trace, frames in results:
        for i, (name, inflected, base, inside, outside, whole) in enumerate(rules):
            if flags and not flags & inside:
                continue
            if not (at == inflected if whole else at.endswith(inflected)):
                continue
            if (i, at) in frames:
                continue
            results.append((at[:len(at) - len(inflected)] + base, outside, (name, *trace), (*frames, (i, at))))
            if len(results) > 5000:
                raise RuntimeError(text)
    return results


def check_rules(c: Checker, sources: Path, words: list[tuple]) -> None:
    source = (sources / "yomitan_rules/japanese-transforms.js").read_text(encoding="utf-8")
    conditions = make_rules.parse_conditions(source)
    parsed = make_rules.parse_rules(source)
    order = list(dict.fromkeys(r.transform for r in parsed))
    rules = [(order.index(r.transform), key(r.inflected), key(r.base) if r.base else "",
              make_rules.mask(conditions, r.conditions_in), make_rules.mask(conditions, r.conditions_out), r.whole)
             for r in parsed]
    cases = (HERE / "yomitan_cases.tsv").read_text(encoding="utf-8").splitlines()
    texts = [line.split("\t")[2] for line in cases if not line.startswith("#")]
    texts += random.Random(4).sample(sorted({f[0] for w in words for f in w[1] + w[2]}), 1000)
    # Words built from pieces of conjugations, deeper than the cases.
    pieces = ["食べ", "飲ま", "させ", "られ", "せ", "なかっ", "て", "い", "た", "ます", "くなり", "ちゃっ", "たかっ", "すぎ"]
    maker = random.Random(5)
    texts += ["".join(maker.choices(pieces, k=maker.randint(2, 7))) for _ in range(1000)]
    longest, rows = 0, []
    for text, answer in zip(texts, c.ask("deinflect", texts)):
        expected = sorted((t, f, tuple(tr)) for t, f, tr, _ in transform(key(text), rules, conditions))
        longest = max(longest, len(expected))
        got = []
        for item in answer.split(" "):
            form, flags, trace = item.split("/")
            got.append((form, int(flags, 16), tuple(map(int, trace.split(","))) if trace else ()))
        rows.append((text, sorted(got), expected))
    c.compare("conjugations (all the forms)", rows)
    print(f"   the most forms of one: {longest}")


def check_golden(c: Checker) -> None:
    """command, query, head[reading] that must be among the first ones (or the first, with ! before)."""
    lines = [line.split("\t") for line in (HERE / "golden.tsv").read_text(encoding="utf-8").splitlines()
             if line and not line.startswith("#")]
    by_command: dict[str, list] = defaultdict(list)
    for command, query, expected in lines:
        by_command[command].append((query, expected))
    for command, queries in by_command.items():
        rows = []
        for (query, expected), answer in zip(queries, c.ask("?" + command, [q for q, _ in queries])):
            top = 1 if expected.startswith("!") else GOLDEN_TOP
            found = re.findall(r"\S+?\[[^\]]*\]", answer)[:GOLDEN_TOP]
            good = expected.lstrip("!") in found[:top]
            rows.append((query, expected if good else " ".join(found or [answer]), expected))
        c.compare(f"golden, {command}", rows)


def main() -> int:
    cli, sources, out, date = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3]), sys.argv[4]
    c = Checker(cli, out, date)
    xml = sources / "JMdict_e/JMdict_e.gz"
    words = read_xml(xml)
    keys = check_keys(c, words)
    check_entries(c, words, tag_codes(xml))
    check_searches(c, keys, words)
    check_rules(c, sources, words)
    check_golden(c)
    print(f"different in all: {c.bad}")
    return 1 if c.bad else 0


if __name__ == "__main__":
    sys.exit(main())
