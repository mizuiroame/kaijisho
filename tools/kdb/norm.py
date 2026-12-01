# SPDX-License-Identifier: AGPL-3.0-or-later
"""The key a Japanese word is stored and searched under. source/kd_norm.c is the same in C."""
import unicodedata

VOWEL_ROWS = {
    "あ": "ぁあかがゕさざただなはばぱまゃやらゎわ",
    "い": "ぃいきぎしじちぢにひびぴみりゐ",
    "う": "ぅうくぐすずっつづぬふぶぷむゅゆるゔ",
    "え": "ぇえけげゖせぜてでねへべぺめれゑ",
    "お": "ぉおこごそぞとどのほぼぽもょよろを",
}
VOWEL_OF = {kana: vowel for vowel, row in VOWEL_ROWS.items() for kana in row}
PROLONGED = "ー"
MIDDLE_DOT = "・"
WAVE_DASH = "〜"


def hiragana(ch: str) -> str:
    cp = ord(ch)
    if 0x30A1 <= cp <= 0x30F6 or cp in (0x30FD, 0x30FE):
        return chr(cp - 0x60)
    return ch


def _lower_ascii(ch: str) -> str:
    return chr(ord(ch) + 32) if "A" <= ch <= "Z" else ch


def normalize(text: str) -> str:
    """NFKC, hiragana, ASCII lower case, the long mark as its vowel; no spaces nor middle dots.

    A word made only of dropped characters keeps its NFKC form, so its key is never empty."""
    composed = unicodedata.normalize("NFKC", text)
    out = []
    for ch in composed:
        ch = _lower_ascii(hiragana(ch))
        if ch == WAVE_DASH:
            ch = "~"
        if ch in " \t\n\r" or ch == MIDDLE_DOT:
            continue
        if ch == PROLONGED and out and out[-1] in VOWEL_OF:
            ch = VOWEL_OF[out[-1]]
        out.append(ch)
    return "".join(out) or composed
