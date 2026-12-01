// SPDX-License-Identifier: AGPL-3.0-or-later
#include "kd_kanji.h"

#include <stdlib.h>
#include <string.h>

#include "kd_reader.h"
#include "kd_text.h"

#define STROKE_UNITS 100.0f  // KanjiVG's hundredths.

// The record of a kanji, with r ready to read it. False if it isn't there. The statement is left reset.
static bool openRecord(KdDb *db, KdSql sql, KdRecord record, uint32_t cp, KdArena **arena, KdReader *r)
{
    *arena = NULL;
    sqlite3_stmt *stmt = kdDbStatement(db, sql);
    if (!stmt)
        return false;
    sqlite3_bind_int64(stmt, 1, (sqlite3_int64)cp);
    const uint8_t *bytes;
    size_t size;
    bool good = sqlite3_step(stmt) == SQLITE_ROW && kdDbUnpack(db, record, stmt, 0, &bytes, &size);
    sqlite3_reset(stmt);
    if (!good)
        return false;
    *arena = kdArenaNew();
    *r = (KdReader){.at = bytes, .end = bytes + size, .arena = *arena};
    return *arena != NULL;
}

static KdTexts readTexts(KdReader *r)
{
    int count = kdReadCount(r);
    const char **items = kdReadArray(r, count, sizeof(*items));
    for (int i = 0; items && i < count; i++)
        items[i] = kdReadText(r);
    return (KdTexts){items, items ? count : 0};
}

bool kdKanjiLoad(KdDb *core, uint32_t cp, KdKanji *out)
{
    memset(out, 0, sizeof(*out));
    KdReader r;
    if (!openRecord(core, KD_SQL_KANJI, KD_RECORD_KANJI, cp, &out->arena, &r))
        return false;
    out->cp = cp;
    out->grade = (int)kdReadNumber(&r);
    out->strokes = (int)kdReadNumber(&r);
    out->frequency = (int)kdReadNumber(&r);
    out->old_jlpt = (int)kdReadNumber(&r);
    out->radical = (int)kdReadNumber(&r);
    out->on = readTexts(&r);
    out->kun = readTexts(&r);
    out->names = readTexts(&r);
    out->meanings = readTexts(&r);
    out->parts = kdReadText(&r);
    out->jlpt = (int)kdReadNumber(&r);
    out->jlpt = out->jlpt > 5 ? 0 : out->jlpt;
    if (kdReadFinished(&r))
        return true;
    kdKanjiFree(out);
    return false;
}

void kdKanjiFree(KdKanji *kanji)
{
    kdArenaFree(kanji->arena);
    memset(kanji, 0, sizeof(*kanji));
}

bool kdKanjiLoadSpanish(KdDb *spanish, uint32_t cp, KdEntry *out)
{
    memset(out, 0, sizeof(*out));
    KdReader r;
    if (!openRecord(spanish, KD_SQL_KANJI_ES, KD_RECORD_KANJI_ES, cp, &out->arena, &r))
        return false;
    KdSense *sense = kdReadArray(&r, 1, sizeof(*sense));
    KdGloss *glosses = NULL;
    int count = 0;
    if (kdReadNumber(&r) == 1) {
        count = kdReadCount(&r);
        glosses = kdReadArray(&r, count, sizeof(*glosses));
    }
    for (int i = 0; glosses && i < count; i++) {
        kdReadNumber(&r);
        glosses[i].text = kdReadText(&r);
    }
    if (!kdReadFinished(&r)) {
        kdEntryFree(out);
        return false;
    }
    sense->glosses = glosses;
    sense->gloss_count = glosses ? count : 0;
    out->senses = sense;
    out->sense_count = 1;
    return true;
}

static void readStroke(KdReader *r, KdStroke *stroke, int64_t at[2])
{
    int curves = kdReadCount(r);
    KdPoint *points = kdReadArray(r, curves * 3 + 1, sizeof(*points));
    for (int i = 0; points && i < curves * 3 + 1; i++) {
        at[0] += kdReadSigned(r);
        at[1] += kdReadSigned(r);
        points[i] = (KdPoint){(float)at[0] / STROKE_UNITS, (float)at[1] / STROKE_UNITS};
    }
    stroke->points = points;
    stroke->curve_count = points ? curves : 0;
}

static bool readDrawing(KdReader *r, KdDrawing *out)
{
    int count = kdReadCount(r);
    KdStroke *strokes = kdReadArray(r, count, sizeof(*strokes));
    int64_t at[2] = {0, 0};
    for (int i = 0; strokes && i < count && !r->bad; i++)
        readStroke(r, &strokes[i], at);
    out->strokes = strokes;
    out->count = strokes ? count : 0;
    if (kdReadFinished(r))
        return true;
    kdDrawingFree(out);
    return false;
}

bool kdDrawingLoad(KdDb *core, uint32_t cp, KdDrawing *out)
{
    memset(out, 0, sizeof(*out));
    KdReader r;
    return openRecord(core, KD_SQL_STROKES, KD_RECORD_STROKES, cp, &out->arena, &r) && readDrawing(&r, out);
}

bool kdDrawingRead(KdDb *core, sqlite3_stmt *row, int column, KdDrawing *out)
{
    const uint8_t *bytes;
    size_t size;
    memset(out, 0, sizeof(*out));
    if (!kdDbUnpack(core, KD_RECORD_STROKES, row, column, &bytes, &size))
        return false;
    out->arena = kdArenaNew();
    KdReader r = {.at = bytes, .end = bytes + size, .arena = out->arena, .bad = !out->arena};
    return readDrawing(&r, out);
}

void kdDrawingFree(KdDrawing *drawing)
{
    kdArenaFree(drawing->arena);
    memset(drawing, 0, sizeof(*drawing));
}

int kdKanjiByReading(KdDb *core, const char *key, uint32_t out[KD_KANJI_HITS_MAX])
{
    sqlite3_stmt *stmt = kdDbStatement(core, KD_SQL_KANJI_READING);
    if (!stmt)
        return 0;
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_STATIC);
    int count = 0;
    while (count < KD_KANJI_HITS_MAX && sqlite3_step(stmt) == SQLITE_ROW) {
        uint32_t cp = (uint32_t)sqlite3_column_int64(stmt, 0);
        bool known = false;
        for (int i = 0; i < count && !known; i++)
            known = out[i] == cp;
        if (!known)
            out[count++] = cp;
    }
    sqlite3_reset(stmt);
    return count;
}

int kdKanjiWords(KdDb *core, uint32_t cp, int *entries, int max)
{
    sqlite3_stmt *stmt = kdDbStatement(core, KD_SQL_KANJI_WORD);
    if (!stmt)
        return 0;
    sqlite3_bind_int64(stmt, 1, (sqlite3_int64)cp);
    sqlite3_bind_int(stmt, 2, max);
    int count = 0;
    while (count < max && sqlite3_step(stmt) == SQLITE_ROW)
        entries[count++] = sqlite3_column_int(stmt, 0);
    sqlite3_reset(stmt);
    return count;
}

#define INFOS_MAX 60000

KdKanjiInfo *kdKanjiInfos(KdDb *core, int *count)
{
    sqlite3_stmt *stmt = kdDbStatement(core, KD_SQL_KANJI_ALL);
    KdKanjiInfo *infos = NULL;
    int room = 0, step = SQLITE_DONE;
    *count = 0;
    while (stmt && *count < INFOS_MAX && (step = sqlite3_step(stmt)) == SQLITE_ROW) {
        if (*count == room) {
            room = room ? room * 2 : 1024;
            KdKanjiInfo *grown = realloc(infos, (size_t)room * sizeof(*grown));
            if (!grown)
                break;
            infos = grown;
        }
        const uint8_t *bytes;
        size_t size;
        if (!kdDbUnpack(core, KD_RECORD_KANJI, stmt, 1, &bytes, &size))
            break;
        KdReader r = {.at = bytes, .end = bytes + size};
        KdKanjiInfo *info = &infos[(*count)++];
        info->cp = (uint32_t)sqlite3_column_int64(stmt, 0);
        info->grade = (uint8_t)kdReadNumber(&r);
        info->strokes = (uint8_t)kdReadNumber(&r);
        info->frequency = (uint16_t)kdReadNumber(&r);
    }
    if (stmt)
        sqlite3_reset(stmt);
    if (stmt && step == SQLITE_DONE && infos)
        return infos;
    free(infos);
    *count = 0;
    return NULL;
}

static int compareInfos(const void *a, const void *b)
{
    uint32_t x = ((const KdKanjiInfo *)a)->cp, y = ((const KdKanjiInfo *)b)->cp;
    return x < y ? -1 : x > y;
}

const KdKanjiInfo *kdKanjiInfo(const KdKanjiInfo *infos, int count, uint32_t cp)
{
    KdKanjiInfo key = {.cp = cp};
    return count > 0 ? bsearch(&key, infos, (size_t)count, sizeof(key), compareInfos) : NULL;
}

// Smaller goes first.
static uint32_t orderOf(const KdKanjiInfo *info)
{
    if (!info)
        return UINT32_MAX;
    if (info->frequency)
        return info->frequency;
    return (info->grade ? 100000u : 200000u) + info->strokes;
}

static int compareOrders(const void *a, const void *b)
{
    const uint32_t *x = a, *y = b;
    return x[0] != y[0] ? (x[0] < y[0] ? -1 : 1) : x[1] < y[1] ? -1 : x[1] > y[1];
}

void kdKanjiSort(const KdKanjiInfo *infos, int count, uint32_t *kanji, int kanji_count)
{
    uint32_t pairs[KD_KANJI_HITS_MAX][2];
    if (kanji_count > KD_KANJI_HITS_MAX)
        return;
    for (int i = 0; i < kanji_count; i++) {
        pairs[i][0] = orderOf(kdKanjiInfo(infos, count, kanji[i]));
        pairs[i][1] = kanji[i];
    }
    if (kanji_count > 1)
        qsort(pairs, (size_t)kanji_count, sizeof(pairs[0]), compareOrders);
    for (int i = 0; i < kanji_count; i++)
        kanji[i] = pairs[i][1];
}

static char *copyColumn(KdArena *arena, sqlite3_stmt *stmt, int column)
{
    const unsigned char *text = sqlite3_column_text(stmt, column);
    int size = sqlite3_column_bytes(stmt, column);
    char *out = text ? kdArenaAlloc(arena, (size_t)size + 1) : NULL;
    if (out)
        memcpy(out, text, (size_t)size);
    return out;
}

static bool readComponent(KdArena *arena, sqlite3_stmt *stmt, KdComponent *out)
{
    out->part = copyColumn(arena, stmt, 0);
    out->shape = copyColumn(arena, stmt, 1);
    out->strokes = sqlite3_column_int(stmt, 2);
    const char *members = copyColumn(arena, stmt, 3);
    if (!out->part || !out->shape || !members)
        return false;
    size_t size = strlen(members);
    uint32_t *cps = kdArenaAlloc(arena, (size + 1) * sizeof(*cps));
    if (!cps)
        return false;
    for (size_t at = 0; at < size;)
        at += (size_t)kdDecode(members + at, size - at, &cps[out->member_count++]);
    out->members = cps;
    return true;
}

bool kdComponentsLoad(KdDb *core, KdComponents *out)
{
    memset(out, 0, sizeof(*out));
    sqlite3_stmt *stmt = kdDbStatement(core, KD_SQL_COMPONENTS);
    out->arena = stmt ? kdArenaNew() : NULL;
    if (!out->arena)
        return false;
    int step = SQLITE_DONE;
    bool good = true;
    while (good && (step = sqlite3_step(stmt)) == SQLITE_ROW) {
        good = out->count < KD_COMPONENTS_MAX && readComponent(out->arena, stmt, &out->items[out->count]);
        out->count += good;
    }
    sqlite3_reset(stmt);
    if (good && step == SQLITE_DONE)
        return true;
    kdComponentsFree(out);
    return false;
}

void kdComponentsFree(KdComponents *components)
{
    kdArenaFree(components->arena);
    memset(components, 0, sizeof(*components));
}

static int compareCps(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

static bool isMember(const KdComponent *c, uint32_t cp)
{
    return c->member_count && bsearch(&cp, c->members, (size_t)c->member_count, sizeof(cp), compareCps);
}

static bool hasAll(const KdComponents *c, const bool *chosen, uint32_t cp)
{
    for (int i = 0; i < c->count; i++)
        if (chosen[i] && !isMember(&c->items[i], cp))
            return false;
    return true;
}

int kdKanjiByComponents(const KdComponents *components, const bool *chosen, uint32_t out[KD_KANJI_HITS_MAX],
                        bool *possible)
{
    const KdComponent *fewest = NULL;
    for (int i = 0; i < components->count; i++)
        if (chosen[i] && (!fewest || components->items[i].member_count < fewest->member_count))
            fewest = &components->items[i];
    for (int i = 0; i < components->count; i++)
        possible[i] = !fewest || chosen[i];
    int count = 0;
    for (int m = 0; fewest && m < fewest->member_count; m++) {
        uint32_t cp = fewest->members[m];
        if (!hasAll(components, chosen, cp))
            continue;
        for (int i = 0; i < components->count; i++)
            possible[i] = possible[i] || isMember(&components->items[i], cp);
        if (count < KD_KANJI_HITS_MAX)
            out[count++] = cp;
    }
    return count;
}
