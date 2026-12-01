// UTF-8, and the key a Japanese word is stored and searched under.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define KD_WORD_MAX 256  // Bytes of a word's key, with its end. JMdict's longest has 111.

// The character at s (size bytes left, at least 1): its bytes. A bad byte counts as one U+FFFD.
int kdDecode(const char *s, size_t size, uint32_t *cp);
// Writes cp (4 bytes at most, no end): its bytes; 0 if it isn't a character.
int kdEncode(uint32_t cp, char *out);
// Copies text (size bytes) cutting it at a character's end; always ends out. Returns the bytes copied.
size_t kdCopy(char *out, size_t out_size, const char *text, size_t size);

bool kdIsKana(uint32_t cp);  // Hiragana, katakana and the long mark.
bool kdIsKanji(uint32_t cp);
// Japanese letters: kana, kanji, 々 and such.
bool kdIsJapanese(uint32_t cp);

// The key of text (size bytes): NFKC, hiragana, small ASCII, the long mark as its vowel, no spaces
// nor middle dots (tools/kdb/norm.py is the same). Returns its bytes, 0 when it's empty or doesn't fit.
size_t kdNormalize(const char *text, size_t size, char out[KD_WORD_MAX]);
