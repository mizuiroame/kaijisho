#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Draws KaiJisho's icons: the kanji 辞 (of 辞書, dictionary) written with a brush.

    python tools/make_icon.py FONT.ttf

Two variants in docs/icons: "seal" (a vermilion seal, the kanji in the paper's color; it's the app's) and "brush"
(the kanji in vermilion over a circle drawn with one stroke, on dark ink). The seal one is also written to icon.jpg
(256 x 256, with Mizuiro's seal) and assets/about_icon.png.

The glyph is Yuji Mai's (Kinuta Font Factory, SIL OFL 1.1, third_party/Yuji-OFL.txt), drawn as a picture: the font
isn't in the app. The rest is drawn here. Needs Pillow and numpy, and ../switch2homebrew-submit/tools/brand.py."""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
SUBMIT = ROOT.parent / "switch2homebrew-submit" / "tools"
WORK, SIZE, SEAL_H = 1024, 256, 46
SEAL_OPACITY = 0.42
KANJI = "辞"
LIGHT, DEEP, DARK = (246, 120, 84), (206, 58, 36), (20, 17, 16)
PAPER = (245, 236, 220)
RNG = np.random.default_rng(20261201)


def noise(scale: int) -> np.ndarray:
    """Smooth random values between 0 and 1; scale: the size of its grain."""
    small = RNG.random((WORK // scale + 2, WORK // scale + 2))
    return np.asarray(Image.fromarray((small * 255).astype(np.uint8)).resize((WORK, WORK), Image.BICUBIC)) / 255


def glyph(font: Path, height: int, center: tuple[int, int]) -> Image.Image:
    face = ImageFont.truetype(str(font), height)
    out = Image.new("L", (WORK, WORK))
    box = face.getbbox(KANJI)
    at = (center[0] - (box[0] + box[2]) // 2, center[1] - (box[1] + box[3]) // 2)
    ImageDraw.Draw(out).text(at, KANJI, font=face, fill=255)
    return out


def worn(mask: Image.Image, dryness: float) -> Image.Image:
    """Edges that aren't quite sharp and spots where the ink didn't take."""
    soft = np.asarray(mask.filter(ImageFilter.GaussianBlur(3))) / 255
    edge = soft + (noise(10) - 0.5) * 0.35
    spots = noise(6) * 0.6 + noise(40) * 0.4
    kept = np.clip((edge - 0.5) * 14 + 0.5, 0, 1) * np.clip((spots - dryness) * 18, 0, 1)
    return Image.fromarray((kept * 255).astype(np.uint8))


def gradient(light: tuple[int, int, int], deep: tuple[int, int, int]) -> Image.Image:
    strip = Image.new("RGB", (1, 256))
    for y in range(256):
        strip.putpixel((0, y), tuple(round(a + (b - a) * y / 255) for a, b in zip(light, deep)))
    return strip.resize((WORK, WORK))


def lit(color: tuple[int, int, int], mask: Image.Image, base: Image.Image, strength: float) -> Image.Image:
    """base with a glow of color around mask."""
    halo = mask.filter(ImageFilter.GaussianBlur(48)).point(lambda v: int(v * strength))
    out = base.copy()
    out.paste(Image.new("RGB", base.size, color), mask=halo)
    return out


def seal(font: Path) -> Image.Image:
    base = gradient((50, 30, 26), DARK)
    tile = Image.new("L", (WORK, WORK))
    ImageDraw.Draw(tile).rounded_rectangle((182, 182, 842, 842), 92, fill=255)
    frame = Image.new("L", (WORK, WORK))
    ImageDraw.Draw(frame).rounded_rectangle((216, 216, 808, 808), 66, outline=255, width=14)
    stamped = worn(tile, 0.10)
    base = lit(DEEP, stamped, base, 0.6)
    base.paste(gradient(LIGHT, DEEP), mask=stamped)
    marks = ImageChops.lighter(worn(frame, 0.12), worn(glyph(font, 520, (512, 512)), 0.03))
    base.paste(Image.new("RGB", base.size, PAPER), mask=ImageChops.multiply(marks, tile))
    return base


def ring() -> Image.Image:
    """A circle drawn with one stroke that dries as it goes round."""
    out = np.zeros((WORK, WORK))
    yy, xx = np.mgrid[0:WORK, 0:WORK]
    radius = np.hypot(xx - 512, (yy - 512) * 1.02)
    turn = (np.arctan2(yy - 512, xx - 512) + np.pi * 0.62) % (2 * np.pi) / (2 * np.pi)
    width = 46 * (1 - 0.65 * turn) + 8
    middle = 372 + 10 * np.sin(turn * 9) + 8 * turn
    bristles = np.asarray(Image.fromarray((RNG.random((1, 128)) * 255).astype(np.uint8)).resize((512, 1), Image.BICUBIC))[0] / 255
    across = np.clip(((radius - middle) / width + 1) / 2, 0, 1)
    streak = bristles[(across * 511).astype(int)]
    inside = np.clip((width - np.abs(radius - middle)) / 3, 0, 1)
    out = inside * np.clip((streak + 0.9 - turn * 1.15) * 6, 0, 1) * (turn < 0.93)
    return Image.fromarray((out * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2))


def brush(font: Path) -> Image.Image:
    base = gradient((46, 28, 25), DARK)
    circle, kanji = ring(), worn(glyph(font, 560, (512, 512)), 0.05)
    base = lit(DEEP, ImageChops.lighter(circle, kanji), base, 0.5)
    base.paste(gradient((150, 52, 36), (104, 34, 24)), mask=circle)
    base.paste(gradient(LIGHT, DEEP), mask=kanji)
    return base


def signed(picture: Image.Image) -> Image.Image:
    sys.path.insert(0, str(SUBMIT))
    import brand
    icon = picture.resize((SIZE, SIZE), Image.LANCZOS).convert("RGBA")
    mark = brand.faded(brand.seal(SEAL_H), SEAL_OPACITY)
    icon.alpha_composite(mark, (SIZE - mark.width - 10, SIZE - mark.height - 10))
    return icon.convert("RGB")


def about(picture: Image.Image) -> Image.Image:
    rounded = Image.new("L", (SIZE * 4, SIZE * 4))
    ImageDraw.Draw(rounded).rounded_rectangle((0, 0, SIZE * 4 - 1, SIZE * 4 - 1), 220, fill=255)
    out = picture.resize((SIZE, SIZE), Image.LANCZOS).convert("RGBA")
    out.putalpha(rounded.resize((SIZE, SIZE), Image.LANCZOS))
    return out


def main() -> None:
    font, folder = Path(sys.argv[1]), ROOT / "docs/icons"
    folder.mkdir(parents=True, exist_ok=True)
    pictures = {"seal": seal(font), "brush": brush(font)}
    for name, picture in pictures.items():
        signed(picture).save(folder / f"icon-{name}.png", optimize=True)
    signed(pictures["seal"]).save(ROOT / "icon.jpg", quality=92)
    about(pictures["seal"]).save(ROOT / "assets/about_icon.png", optimize=True)


if __name__ == "__main__":
    main()
