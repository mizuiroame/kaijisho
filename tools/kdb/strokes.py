# SPDX-License-Identifier: AGPL-3.0-or-later
"""KanjiVG's strokes as cubic curves in hundredths of its unit (the drawing is 109 x 109)."""
import gzip
import re
from collections.abc import Iterator
from decimal import ROUND_HALF_EVEN, Decimal
from pathlib import Path

from . import DataError
from .codec import Packer

KANJI = re.compile(r'<kanji id="kvg:kanji_([0-9a-f]{5})">(.*?)</kanji>', re.S)
PATH = re.compile(r'<path [^>]*?\bd="([^"]*)"')
TOKEN = re.compile(r"[A-Za-z]|[-+]?(?:\d+\.?\d*|\.\d+)")
CLEAN_PATH = re.compile(r"[MmCcSs0-9.,+\-\s]*$")
UNITS = 100
ARGUMENTS = {"M": 2, "C": 6, "S": 4}

Point = tuple[Decimal, Decimal]
Curve = tuple[Point, Point, Point]


def _points(numbers: list[Decimal], origin: Point) -> list[Point]:
    return [(origin[0] + x, origin[1] + y) for x, y in zip(numbers[::2], numbers[1::2])]


def _commands(d: str) -> Iterator[tuple[str, list[Decimal]]]:
    """(command, its numbers), a repeated command's numbers split in groups."""
    if not CLEAN_PATH.match(d):
        raise DataError(f"unknown path: {d[:60]}")
    tokens, i = TOKEN.findall(d), 0
    while i < len(tokens):
        command, i = tokens[i], i + 1
        if command.upper() not in ARGUMENTS:
            raise DataError(f"a number without a command in {d[:60]}")
        size, groups = ARGUMENTS[command.upper()], 0
        while i < len(tokens) and not tokens[i].isalpha():
            numbers = [Decimal(t) for t in tokens[i:i + size]]
            if len(numbers) != size or (command in "Mm" and groups):
                raise DataError(f"unexpected numbers in {d[:60]}")
            yield command, numbers
            i, groups = i + size, groups + 1


def path_curves(d: str) -> tuple[Point, list[Curve]]:
    """The start and the absolute cubic curves of an SVG path of M, C and S commands."""
    zero = (Decimal(0), Decimal(0))
    start, at, control, curves = None, zero, zero, []
    for command, numbers in _commands(d):
        points = _points(numbers, at if command.islower() else zero)
        if command in "Mm":
            if start is not None:
                raise DataError(f"two starts in {d[:60]}")
            start = at = control = points[0]
            continue
        if start is None:
            raise DataError(f"no start in {d[:60]}")
        if command in "Ss":
            points.insert(0, (2 * at[0] - control[0], 2 * at[1] - control[1]))
        curves.append(tuple(points))
        at, control = points[2], points[1]
    if start is None:
        raise DataError("an empty path")
    return start, curves


def _unit(value: Decimal) -> int:
    return int((value * UNITS).quantize(Decimal(1), ROUND_HALF_EVEN))


def pack_strokes(paths: list[str]) -> bytes:
    """Strokes, each its number of curves, then every point relative to the one before."""
    p = Packer()
    p.num(len(paths))
    x = y = 0
    for d in paths:
        start, curves = path_curves(d)
        p.num(len(curves))
        for point in [start, *(q for curve in curves for q in curve)]:
            nx, ny = _unit(point[0]), _unit(point[1])
            p.signed(nx - x)
            p.signed(ny - y)
            x, y = nx, ny
    return p.getvalue()


def read_strokes(path: Path) -> Iterator[tuple[str, list[str]]]:
    with gzip.open(path, "rt", encoding="utf-8") as f:
        text = f.read()
    found = 0
    for match in KANJI.finditer(text):
        found += 1
        yield chr(int(match[1], 16)), PATH.findall(match[2])
    if found == 0 or found != text.count("<kanji "):
        raise DataError("unknown KanjiVG file")
