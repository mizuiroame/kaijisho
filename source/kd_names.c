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

static bool hasName(const KdName *names, int count, int id)
{
    for (int i = 0; i < count; i++)
        if (names[i].id == id)
            return true;
    return false;
}

// The keys of a search's text: Japanese as it is, romaji as each of its kana readings.
static int searchKeys(const char *text, char keys[KD_ROMAJI_MAX][KD_WORD_MAX])
{
    if (!kdLooksRomaji(text))
        return kdNormalize(text, strlen(text), keys[0]) > 0 ? 1 : 0;
    char kana[KD_ROMAJI_MAX][KD_WORD_MAX];
    int readings = kdRomajiToKana(text, kana), count = 0;
    for (int i = 0; i < readings; i++)
        if (kdNormalize(kana[i], strlen(kana[i]), keys[count]) > 0)
            count++;
    return count;
}

int kdNamesSearch(KdDb *names, const char *text, KdName *out, int max)
{
    char keys[KD_ROMAJI_MAX][KD_WORD_MAX];
    KdName found[KD_NAMES_MAX];
    int key_count = searchKeys(text, keys), count = 0;
    for (int k = 0; k < key_count && count < max; k++) {
        int got = kdNamesFind(names, keys[k], found, max < KD_NAMES_MAX ? max : KD_NAMES_MAX);
        if (got < 0)
            return -1;
        for (int i = 0; i < got && count < max; i++)
            if (!hasName(out, count, found[i].id))
                out[count++] = found[i];
    }
    return count;
}
