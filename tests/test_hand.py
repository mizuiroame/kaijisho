#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""How well characters written by hand are recognized, by how many strokes they have:

    python3 -I test_hand.py build/hand_cli CORE.db ../data/dl synthetic|tomoe [SEED]

 synthetic: KanjiVG's own drawings, bent, moved, and with the mistakes people make. The same drawings are the
    templates, so this is optimistic about shapes; it measures the tolerance.
 tomoe: Tomoe 0.6.0's handwriting-ja.xml (LGPL 2.1, drawn by its authors, not from KanjiVG). Only read here for
    this test: neither it nor anything made from it is in the app or the repository. The recognizer was tuned with
    the synthetic inks only."""
import gzip
import math
import random
import re
import subprocess
import sys
import tarfile
import xml.etree.ElementTree as ET
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))

from kdb import strokes as vg  # noqa: E402

Ink = list[list[tuple[float, float]]]
BANDS = [(1, 1), (2, 3), (4, 5), (6, 8), (9, 12), (13, 16), (17, 20), (21, 40)]
CURVE_STEPS = 6
SAMPLE = 3000


def is_wanted(char: str) -> bool:
    cp = ord(char)
    return 0x3041 <= cp <= 0x30FA or cp in (0x3005, 0x3006, 0x3007) or 0x3400 <= cp <= 0x9FFF or cp >= 0x20000


def flatten(path: str) -> list[tuple[float, float]]:
    start, curves = vg.path_curves(path)
    at = (float(start[0]), float(start[1]))
    out = [at]
    for curve in curves:
        (ax, ay), (bx, by), (cx, cy) = [(float(x), float(y)) for x, y in curve]
        for i in range(1, CURVE_STEPS + 1):
            t = i / CURVE_STEPS
            u = 1 - t
            out.append((u**3 * at[0] + 3 * u * u * t * ax + 3 * u * t * t * bx + t**3 * cx,
                        u**3 * at[1] + 3 * u * u * t * ay + 3 * u * t * t * by + t**3 * cy))
        at = (cx, cy)
    return out


def kanjivg(sources: Path) -> dict[str, Ink]:
    drawings = vg.read_strokes(sources / "kanjivg/kanjivg.xml.gz")
    return {char: [flatten(p) for p in paths] for char, paths in drawings if is_wanted(char) and paths}


def tomoe(sources: Path) -> dict[str, Ink]:
    found: dict[str, Ink] = {}
    with tarfile.open(sources / "tomoe/tomoe.tar.gz") as tar:
        data = tar.extractfile("tomoe-0.6.0.orig/data/handwriting-ja.xml").read()
    text = re.sub(r"<!DOCTYPE[^>]*>", "", data.decode("utf-8"))
    for node in ET.fromstring(text).iter("character"):
        char = node.findtext("utf8") or node.findtext("literal")
        ink = [[(float(p.get("x")), float(p.get("y"))) for p in s.iter("point")] for s in node.iter("stroke")]
        if char and len(char) == 1 and is_wanted(char) and ink:
            found[char] = ink
    return found


def warp(ink: Ink, rng: random.Random) -> Ink:
    """Another hand: the whole turned, slanted and stretched, and bent smoothly."""
    angle, slant = math.radians(rng.gauss(0, 5)), rng.gauss(0, 0.10)
    sx, sy = rng.uniform(0.75, 1.3), rng.uniform(0.75, 1.3)
    bends = [(rng.gauss(0, 3), rng.uniform(0.02, 0.06), rng.uniform(0, 6.28)) for _ in range(4)]

    def move(x: float, y: float) -> tuple[float, float]:
        x, y = x + bends[0][0] * math.sin(y * bends[0][1] + bends[0][2]), y + bends[1][0] * math.sin(x * bends[1][1] + bends[1][2])
        x, y = x + bends[2][0] * math.sin(x * bends[2][1] + bends[2][2]), y + bends[3][0] * math.sin(y * bends[3][1] + bends[3][2])
        x, y = (x - 54) * sx + (y - 54) * slant, (y - 54) * sy
        return x * math.cos(angle) - y * math.sin(angle), x * math.sin(angle) + y * math.cos(angle)

    return [[move(x, y) for x, y in s] for s in ink]


def shake(ink: Ink, rng: random.Random) -> Ink:
    """Each stroke moved, its length changed, its points not quite there."""
    out = []
    for s in ink:
        dx, dy, size = rng.gauss(0, 3.2), rng.gauss(0, 3.2), rng.gauss(1, 0.12)
        cx, cy = sum(p[0] for p in s) / len(s), sum(p[1] for p in s) / len(s)
        out.append([((x - cx) * size + cx + dx + rng.gauss(0, 0.6), (y - cy) * size + cy + dy + rng.gauss(0, 0.6)) for x, y in s])
    return out


def mistake(ink: Ink, kind: str, rng: random.Random) -> Ink:
    out = [list(s) for s in ink]
    if kind == "order":
        rng.shuffle(out)
    elif kind == "direction":
        out = [s[::-1] if rng.random() < 0.3 else s for s in out]
    elif kind == "joined":
        i = rng.randrange(max(1, len(out) - 1))
        if len(out) > 1:
            out[i:i + 2] = [out[i] + out[i + 1]]
    elif kind == "missing" and len(out) > 2:
        del out[rng.randrange(len(out))]
    elif kind == "extra":
        i = rng.randrange(len(out))
        middle = max(1, len(out[i]) // 2)
        out[i:i + 1] = [out[i][:middle + 1], out[i][middle:]]
    return out


def ask(command: list[str], inks: list[Ink]) -> list[list[str]]:
    lines = "".join(";".join(" ".join(f"{x:.2f},{y:.2f}" for x, y in s) for s in ink) + "\n" for ink in inks)
    done = subprocess.run(command, input=lines.encode(), capture_output=True, check=True)
    print("  ", done.stderr.decode().strip().replace("\n", "; "))
    return [[chr(int(c, 16)) for c in line.split()] for line in done.stdout.decode().split("\n")[:-1]]


SAME = {frozenset(pair) for pair in ("ハ八", "ニ二", "カ力", "エ工", "ロ口", "タ夕", "ト卜", "へヘ", "べベ", "ぺペ", "一ー", "ミ三", "チ千", "オ才", "リり", "シン",
                                     "口囗", "日曰", "ロ囗")}


def same(a: str, b: str) -> bool:
    """Drawn alike: へ and ヘ, カ and 力. Nobody could tell them apart by their strokes; also small kana."""
    return a == b or (frozenset((a, b)) in SAME and {a, b} != {"シ", "ン"}) or small(a) == small(b)


def small(c: str) -> str:
    table = str.maketrans("ぁぃぅぇぉっゃゅょゎゕゖァィゥェォッャュョヮヵヶ", "あいうえおつやゆよわかけアイウエオツヤユヨワカケ")
    return c.translate(table)


def report(title: str, chars: list[str], sizes: list[int], answers: list[list[str]]) -> None:
    print(title)
    rows: dict[tuple, list[int]] = defaultdict(lambda: [0, 0, 0, 0, 0])
    for char, size, answer in zip(chars, sizes, answers):
        band = next(b for b in BANDS if b[0] <= size <= b[1])
        place = next((i for i, a in enumerate(answer) if same(a, char)), 99)
        for key in (band, (0, 99)):
            row = rows[key]
            row[0] += 1
            row[1] += place == 0
            row[2] += place < 5
            row[3] += place < 10
            row[4] += place < 24
    for band, (n, one, five, ten, all_shown) in sorted(rows.items()):
        name = "all" if band == (0, 99) else f"{band[0]}-{band[1]} strokes"
        print(f"   {name:14} {n:6}   top 1 {one / n:6.1%}   top 5 {five / n:6.1%}   top 10 {ten / n:6.1%}   shown {all_shown / n:6.1%}")


def synthetic(command: list[str], drawings: dict[str, Ink], seed: int) -> None:
    rng = random.Random(seed)
    chars = rng.sample(sorted(drawings), min(SAMPLE, len(drawings)))
    for kind in ("none", "order", "direction", "joined", "missing", "extra"):
        inks = [mistake(shake(warp(drawings[c], rng), rng), kind, rng) for c in chars]
        report(f"synthetic, mistake: {kind}", chars, [len(drawings[c]) for c in chars], ask(command, inks))


def external(command: list[str], drawings: dict[str, Ink], known: dict[str, Ink]) -> None:
    chars = sorted(c for c in drawings if c in known)
    print(f"Tomoe's characters: {len(drawings)}, also in KanjiVG: {len(chars)}")
    equal = sum(len(drawings[c]) == len(known[c]) for c in chars)
    print(f"with the same number of strokes: {equal}")
    report("Tomoe, all", chars, [len(known[c]) for c in chars], ask(command, [drawings[c] for c in chars]))
    kana = [c for c in chars if ord(c) < 0x3100]
    report("Tomoe, kana", kana, [len(known[c]) for c in kana], ask(command, [drawings[c] for c in kana]))


def main() -> None:
    command, sources, kind = sys.argv[1:3], Path(sys.argv[3]), sys.argv[4]
    drawings = kanjivg(sources)
    if kind == "synthetic":
        synthetic(command, drawings, int(sys.argv[5]) if len(sys.argv) > 5 else 1)
    else:
        external(command, tomoe(sources), drawings)


if __name__ == "__main__":
    main()
