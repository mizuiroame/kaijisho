#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Draws KaiDictionary's icon: three columns of Japanese text under a magnifying glass.

    python tools/make_icon.py        writes icon.jpg (256 x 256, with Mizuiro's seal) and assets/about_icon.png

Needs Pillow, and ../switch2homebrew-submit/tools/brand.py for the seal."""
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
SUBMIT = ROOT.parent / "switch2homebrew-submit" / "tools"
WORK, SIZE, SEAL_H = 1024, 256, 46
SEAL_OPACITY = 0.42
LIGHT, DEEP, DARK = (255, 150, 112), (222, 72, 48), (20, 17, 17)


def columns() -> Image.Image:
    """The text, without what the glass and its rim cover."""
    shape = Image.new("L", (WORK, WORK))
    draw = ImageDraw.Draw(shape)
    for i, length in enumerate((560, 470, 330)):  # From the right, as Japanese is read.
        x = 690 - i * 170
        draw.rounded_rectangle((x, 210, x + 96, 210 + length), 48, fill=255)
    draw.ellipse((190, 400, 630, 840), fill=0)
    draw.line((560, 770, 760, 900), fill=0, width=150)
    return shape


def glass() -> Image.Image:
    out = Image.new("L", (WORK, WORK))
    draw = ImageDraw.Draw(out)
    draw.line((560, 762, 712, 868), fill=255, width=92)
    draw.ellipse((666, 822, 758, 914), fill=255)
    draw.ellipse((224, 434, 596, 806), fill=255)
    draw.ellipse((292, 502, 528, 738), fill=0)
    return out


def gradient(light: tuple[int, int, int], deep: tuple[int, int, int]) -> Image.Image:
    strip = Image.new("RGB", (1, 256))
    for y in range(256):
        strip.putpixel((0, y), tuple(round(a + (b - a) * y / 255) for a, b in zip(light, deep)))
    return strip.resize((WORK, WORK))


def picture() -> Image.Image:
    symbol = columns()
    symbol.paste(255, mask=glass())
    base = gradient((46, 28, 25), DARK)
    glow = symbol.filter(ImageFilter.GaussianBlur(40)).point(lambda v: int(v * 0.55))
    base.paste(Image.new("RGB", base.size, DEEP), mask=glow)
    base.paste(gradient(LIGHT, DEEP), mask=symbol)
    return base.resize((SIZE, SIZE), Image.LANCZOS)


def main() -> None:
    sys.path.insert(0, str(SUBMIT))
    import brand
    icon = picture().convert("RGBA")
    rounded = Image.new("L", (SIZE * 4, SIZE * 4))
    ImageDraw.Draw(rounded).rounded_rectangle((0, 0, SIZE * 4 - 1, SIZE * 4 - 1), 220, fill=255)
    about = icon.copy()
    about.putalpha(rounded.resize((SIZE, SIZE), Image.LANCZOS))
    about.save(ROOT / "assets/about_icon.png", optimize=True)
    mark = brand.faded(brand.seal(SEAL_H), SEAL_OPACITY)
    icon.alpha_composite(mark, (SIZE - mark.width - 10, SIZE - mark.height - 10))
    icon.convert("RGB").save(ROOT / "icon.jpg", quality=92)


if __name__ == "__main__":
    main()
