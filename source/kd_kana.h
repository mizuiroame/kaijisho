// Romaji typed on the keyboard, as the kana it can stand for.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "kd_text.h"

#define KD_ROMAJI_MAX 16  // Readings of one text: "shinyou" is しにょう and しんよう.

// Only letters, long vowels (ō, ô), spaces, "'" and "-".
bool kdLooksRomaji(const char *text);
// The hiragana readings of text (Hepburn, kunrei and what Japanese keyboards take), the likeliest
// first. How many; 0 when some letters aren't kana ("house").
int kdRomajiToKana(const char *text, char out[KD_ROMAJI_MAX][KD_WORD_MAX]);
