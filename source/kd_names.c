// SPDX-License-Identifier: AGPL-3.0-or-later
#include "kd_names.h"

#include <stdio.h>
#include <string.h>

#include "kd_kana.h"
#include "kd_text.h"

#define TYPES_MAX 31  // A bit each (tools/kdb/names.py).
#define CODE_MAX 16

typedef struct {
    char codes[TYPES_MAX][CODE_MAX];
    int count;
} Types;

// The name types' codes, by their bit; false if they can't be read.
static bool readTypes(KdDb *db, Types *out)
{
    sqlite3_stmt *stmt = kdDbStatement(db, KD_SQL_NAME_TYPES);
    out->count = 0;
    if (!stmt)
        return false;
    int step;
    while ((step = sqlite3_step(stmt)) == SQLITE_ROW) {
        int id = sqlite3_column_int(stmt, 0);
        const char *code = (const char *)sqlite3_column_text(stmt, 1);
        if (id < 0 || id >= TYPES_MAX || !code)
            continue;
        kdCopy(out->codes[id], CODE_MAX, code, strlen(code));
        if (id + 1 > out->count)
            out->count = id + 1;
    }
    return step == SQLITE_DONE;
}

static void kindsText(const Types *types, uint32_t bits, char *out, size_t size)
{
    size_t used = 0;
    out[0] = 0;
    for (int i = 0; i < types->count; i++) {
        if (!(bits & 1u << i) || !types->codes[i][0])
            continue;
        int n = snprintf(out + used, size - used, "%s%s", used ? "," : "", types->codes[i]);
        if (n < 0 || (size_t)n >= size - used)
            break;  // Whole codes only.
        used += (size_t)n;
    }
    out[used] = 0;
}

static void columnText(sqlite3_stmt *stmt, int column, char *out, size_t size)
{
    const char *text = (const char *)sqlite3_column_text(stmt, column);
    kdCopy(out, size, text ? text : "", text ? strlen(text) : 0);
}

int kdNamesFind(KdDb *names, const char *key, KdName *out, int max)
{
    Types types;
    if (!names || !readTypes(names, &types))
        return -1;
    sqlite3_stmt *stmt = kdDbStatement(names, KD_SQL_NAMES);
    if (!stmt)
        return -1;
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 2, max);
    int count = 0, step;
    while (count < max && (step = sqlite3_step(stmt)) == SQLITE_ROW) {
        KdName *n = &out[count++];
        n->id = sqlite3_column_int(stmt, 0);
        columnText(stmt, 1, n->head, sizeof(n->head));
        columnText(stmt, 2, n->reading, sizeof(n->reading));
        kindsText(&types, (uint32_t)sqlite3_column_int64(stmt, 3), n->kinds, sizeof(n->kinds));
        columnText(stmt, 4, n->trans, sizeof(n->trans));
    }
    if (count < max && step != SQLITE_DONE)
        return -1;
    return count;
}

#define SPELLINGS_MAX 8  // Romaji spellings of a search, the typed one first.
#define KEYS_MAX 24       // Their kana keys.

static bool isVowel(char c)
{
    return c && strchr("aiueo", c) != NULL;
}

// Where a romaji name may have left a long vowel out: an o or a u after a consonant, before a consonant or the end.
static bool mayBeLong(const char *s, size_t at)
{
    bool after_consonant = at == 0 || !isVowel(s[at - 1]);
    return (s[at] == 'o' || s[at] == 'u') && after_consonant && !isVowel(s[at + 1]) && s[at + 1] != 'h';
}

// Hepburn leaves the long vowels of names out: "Sato" is さとう, "Tokyo" とうきょう, "Ono" おの or おおの. The typed
// text (in lower case), then the spellings with its o made ou or oo and its u made uu, the fewer added the earlier.
static int spellings(const char *text, char out[SPELLINGS_MAX][KD_WORD_MAX])
{
    size_t from[SPELLINGS_MAX] = {0}, size = strlen(text);
    if (size + 1 >= KD_WORD_MAX)
        return 0;
    for (size_t i = 0; i <= size; i++)
        out[0][i] = (char)(text[i] >= 'A' && text[i] <= 'Z' ? text[i] + 32 : text[i]);
    int count = 1;
    for (int i = 0; i < count && count < SPELLINGS_MAX; i++) {
        const char *s = out[i];
        size_t length = strlen(s);
        for (size_t at = from[i]; s[at] && length + 2 < KD_WORD_MAX && count < SPELLINGS_MAX; at++) {
            if (!mayBeLong(s, at))
                continue;
            for (const char *added = s[at] == 'o' ? "uo" : "u"; *added && count < SPELLINGS_MAX; added++) {
                memcpy(out[count], s, at + 1);
                out[count][at + 1] = *added;
                memcpy(out[count] + at + 2, s + at + 1, length - at);
                from[count++] = at + 2;
            }
        }
    }
    return count;
}

// The keys of a search's text: Japanese as it is, romaji as the kana readings of each of its spellings.
static int searchKeys(const char *text, char keys[KEYS_MAX][KD_WORD_MAX])
{
    if (!kdLooksRomaji(text))
        return kdNormalize(text, strlen(text), keys[0]) > 0 ? 1 : 0;
    char spelled[SPELLINGS_MAX][KD_WORD_MAX], kana[KD_ROMAJI_MAX][KD_WORD_MAX], key[KD_WORD_MAX];
    int count = 0, spelling_count = spellings(text, spelled);
    for (int s = 0; s < spelling_count; s++) {
        int readings = kdRomajiToKana(spelled[s], kana);
        for (int i = 0; i < readings && count < KEYS_MAX; i++) {
            bool known = kdNormalize(kana[i], strlen(kana[i]), key) <= 0;
            for (int k = 0; k < count && !known; k++)
                known = strcmp(keys[k], key) == 0;
            if (!known)
                memcpy(keys[count++], key, KD_WORD_MAX);
        }
    }
    return count;
}

// Puts a name among the found ones, kept by number (the most used first) and at most max; each once.
static void keep(KdName *out, int *count, int max, const KdName *name)
{
    for (int i = 0; i < *count; i++)
        if (out[i].id == name->id)
            return;
    if (*count == max && out[max - 1].id < name->id)
        return;
    int at = *count < max ? (*count)++ : max - 1;
    for (; at > 0 && out[at - 1].id > name->id; at--)
        out[at] = out[at - 1];
    out[at] = *name;
}

int kdNamesSearch(KdDb *names, const char *text, KdName *out, int max)
{
    char keys[KEYS_MAX][KD_WORD_MAX];
    KdName found[KD_NAMES_MAX];
    if (max > KD_NAMES_MAX)
        max = KD_NAMES_MAX;
    int key_count = searchKeys(text, keys), count = 0;
    for (int k = 0; k < key_count && max > 0; k++) {
        int got = kdNamesFind(names, keys[k], found, max);
        if (got < 0)
            return -1;
        for (int i = 0; i < got; i++)
            keep(out, &count, max, &found[i]);
    }
    return count;
}
