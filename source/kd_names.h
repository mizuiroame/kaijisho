// Proper names (JMnedict, the optional names package): the names written or read as a search key.
#pragma once

#include "kd_db.h"

#define KD_NAMES_MAX 20
#define KD_NAME_KINDS_MAX 64

typedef struct {
    int id;          // From 5000000 (never a JMdict word's), the most used first (tools/kdb/name_rank.py).
    char head[96];   // As written; kana when it has no kanji.
    char reading[96];  // "" when head is the reading.
    char kinds[KD_NAME_KINDS_MAX];  // Its kinds' codes, as "surname,place" (tagName shows them).
    char trans[240];  // Its romanizations or translations, "; " between them.
} KdName;

// The names with the key (kdNormalize) as a written form or a reading, by their number (the most used first);
// at most max.
// -1 if the database failed or was stopped.
int kdNamesFind(KdDb *names, const char *key, KdName *out, int max);
// The names of a search's text: Japanese as typed, or romaji as each of its kana readings, also with the long
// vowels Hepburn leaves out ("sato" is さと and さとう); each once, the most used first, at most max. -1 as above.
int kdNamesSearch(KdDb *names, const char *text, KdName *out, int max);
