// SPDX-License-Identifier: AGPL-3.0-or-later
#include "kd_entry.h"

#include <stdio.h>
#include <string.h>

#include "kd_reader.h"
#include "kd_text.h"

#define SUMMARY_SENSES 3
#define KD_JLPT_MAX 5
#define FORM_COMMON 1u
#define FORM_NO_KANJI 2u
#define LOAN_WASEI 1u
#define LOAN_PARTIAL 2u

static KdNumbers readNumbers(KdReader *r)
{
    int count = kdReadCount(r);
    uint32_t *items = kdReadArray(r, count, sizeof(*items));
    for (int i = 0; items && i < count; i++)
        items[i] = kdReadNumber(r);
    return (KdNumbers){items, items ? count : 0};
}

// Numbers of forms: each must be one of the limit forms there are.
static KdNumbers readIndexes(KdReader *r, int limit)
{
    KdNumbers numbers = readNumbers(r);
    for (int i = 0; i < numbers.count; i++)
        if (numbers.items[i] >= (uint32_t)limit)
            r->bad = true;
    return numbers;
}

static KdTexts readTexts(KdReader *r)
{
    int count = kdReadCount(r);
    const char **items = kdReadArray(r, count, sizeof(*items));
    for (int i = 0; items && i < count; i++)
        items[i] = kdReadText(r);
    return (KdTexts){items, items ? count : 0};
}

static void readKanjiForms(KdReader *r, KdEntry *entry)
{
    int count = kdReadCount(r);
    KdWordForm *forms = kdReadArray(r, count, sizeof(*forms));
    for (int i = 0; forms && i < count; i++) {
        forms[i].text = kdReadText(r);
        forms[i].common = kdReadNumber(r) & FORM_COMMON;
        forms[i].info = readNumbers(r);
    }
    entry->kanji = forms;
    entry->kanji_count = forms ? count : 0;
}

static void readKanaForms(KdReader *r, KdEntry *entry)
{
    int count = kdReadCount(r);
    KdWordForm *forms = kdReadArray(r, count, sizeof(*forms));
    for (int i = 0; forms && i < count; i++) {
        forms[i].text = kdReadText(r);
        uint32_t flags = kdReadNumber(r);
        forms[i].common = flags & FORM_COMMON;
        forms[i].no_kanji = flags & FORM_NO_KANJI;
        forms[i].restricted = readIndexes(r, entry->kanji_count);
        forms[i].info = readNumbers(r);
    }
    entry->kana = forms;
    entry->kana_count = forms ? count : 0;
}

static void readGlosses(KdReader *r, KdSense *sense)
{
    int count = kdReadCount(r);
    KdGloss *glosses = kdReadArray(r, count, sizeof(*glosses));
    for (int i = 0; glosses && i < count; i++) {
        uint32_t kind = kdReadNumber(r);
        if (kind > KD_GLOSS_TRADEMARK)
            r->bad = true;
        glosses[i].kind = (KdGlossKind)kind;
        glosses[i].text = kdReadText(r);
    }
    sense->glosses = glosses;
    sense->gloss_count = glosses ? count : 0;
}

static void readLoans(KdReader *r, KdSense *sense)
{
    int count = kdReadCount(r);
    KdLoan *loans = kdReadArray(r, count, sizeof(*loans));
    for (int i = 0; loans && i < count; i++) {
        loans[i].language = kdReadText(r);
        uint32_t flags = kdReadNumber(r);
        loans[i].wasei = flags & LOAN_WASEI;
        loans[i].partial = flags & LOAN_PARTIAL;
        loans[i].text = kdReadText(r);
    }
    sense->loans = loans;
    sense->loan_count = loans ? count : 0;
}

static void readSense(KdReader *r, const KdEntry *entry, KdSense *sense)
{
    sense->pos = readNumbers(r);
    sense->field = readNumbers(r);
    sense->misc = readNumbers(r);
    sense->dialect = readNumbers(r);
    sense->only_kanji = readIndexes(r, entry->kanji_count);
    sense->only_kana = readIndexes(r, entry->kana_count);
    sense->notes = readTexts(r);
    sense->see = readTexts(r);
    sense->opposite = readTexts(r);
    readLoans(r, sense);
    readGlosses(r, sense);
}

static int readJlpt(KdReader *r)
{
    uint32_t level = kdReadNumber(r);
    if (level > KD_JLPT_MAX)
        r->bad = true;
    return (int)level;
}

static void readEntry(KdReader *r, KdEntry *entry)
{
    readKanjiForms(r, entry);
    readKanaForms(r, entry);
    int count = kdReadCount(r);
    KdSense *senses = kdReadArray(r, count, sizeof(*senses));
    for (int i = 0; senses && i < count; i++)
        readSense(r, entry, &senses[i]);
    entry->senses = senses;
    entry->sense_count = senses ? count : 0;
    entry->jlpt = readJlpt(r);
    if (entry->kana_count == 0)
        r->bad = true;
}

static void readSpanish(KdReader *r, KdEntry *entry)
{
    int count = kdReadCount(r);
    KdSense *senses = kdReadArray(r, count, sizeof(*senses));
    for (int i = 0; senses && i < count; i++)
        readGlosses(r, &senses[i]);
    entry->senses = senses;
    entry->sense_count = senses ? count : 0;
}

static bool load(KdDb *db, int id, KdEntry *entry, void (*read)(KdReader *r, KdEntry *entry))
{
    memset(entry, 0, sizeof(*entry));
    sqlite3_stmt *stmt = kdDbStatement(db, KD_SQL_ENTRY);
    if (!stmt)
        return false;
    sqlite3_bind_int(stmt, 1, id);
    const uint8_t *bytes;
    size_t size;
    KdReader r = {.bad = true};
    if (sqlite3_step(stmt) == SQLITE_ROW && kdDbUnpack(db, KD_RECORD_ENTRY, stmt, 1, &bytes, &size)) {
        entry->id = id;
        entry->rank = sqlite3_column_int(stmt, 0);
        entry->arena = kdArenaNew();
        r = (KdReader){.at = bytes, .end = bytes + size, .arena = entry->arena, .bad = !entry->arena};
        if (!r.bad)
            read(&r, entry);
    }
    sqlite3_reset(stmt);
    if (kdReadFinished(&r))
        return true;
    kdEntryFree(entry);
    return false;
}

bool kdEntryLoad(KdDb *core, int id, KdEntry *entry)
{
    return load(core, id, entry, readEntry);
}

bool kdEntryLoadSpanish(KdDb *spanish, int id, KdEntry *entry)
{
    return load(spanish, id, entry, readSpanish);
}

void kdEntryFree(KdEntry *entry)
{
    kdArenaFree(entry->arena);
    memset(entry, 0, sizeof(*entry));
}

static KdSentence readSentence(KdReader *r)
{
    KdSentence s;
    s.id = (int)kdReadNumber(r);
    s.text = kdReadText(r);
    s.author = kdReadText(r);
    return s;
}

// The example's sentence in lang, from the translation table. Empty if there's none; false if it's damaged.
static bool readLocal(KdDb *db, int example, const char *lang, KdArena *arena, KdSentence *out)
{
    *out = (KdSentence){0, "", ""};
    sqlite3_stmt *stmt = kdDbHasTranslations(db) ? kdDbStatement(db, KD_SQL_TRANSLATION) : NULL;
    if (!stmt)
        return true;
    sqlite3_bind_int(stmt, 1, example);
    sqlite3_bind_text(stmt, 2, lang, -1, SQLITE_STATIC);
    const uint8_t *bytes = NULL;
    size_t size = 0;
    bool good = true;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        good = kdDbUnpack(db, KD_RECORD_TRANSLATION, stmt, 0, &bytes, &size);
        KdReader r = {.at = bytes, .end = bytes + size, .arena = arena, .bad = !good};
        KdSentence s = readSentence(&r);
        good = kdReadFinished(&r);
        if (good)
            *out = s;
    }
    sqlite3_reset(stmt);
    return good;
}

static bool readExample(KdDb *db, sqlite3_stmt *stmt, const char *lang, KdArena *arena, KdExample *out)
{
    const char *word = (const char *)sqlite3_column_text(stmt, 1);
    int word_size = sqlite3_column_bytes(stmt, 1);
    char *copy = word ? kdArenaAlloc(arena, (size_t)word_size + 1) : NULL;
    const uint8_t *bytes;
    size_t size;
    if (!copy || !kdDbUnpack(db, KD_RECORD_EXAMPLE, stmt, 2, &bytes, &size))
        return false;
    memcpy(copy, word, (size_t)word_size);
    KdReader r = {.at = bytes, .end = bytes + size, .arena = arena};
    out->sense = sqlite3_column_int(stmt, 0);
    out->word = copy;
    out->japanese = readSentence(&r);
    out->english = readSentence(&r);
    out->spanish = readSentence(&r);
    out->local = (KdSentence){0, "", ""};
    if (!kdReadFinished(&r))
        return false;
    if (!strcmp(lang, "es"))
        out->local = out->spanish;  // Kept in the example's own record, as 0.2.0 reads it.
    else if (lang[0] && strcmp(lang, "en") != 0)
        return readLocal(db, sqlite3_column_int(stmt, 3), lang, arena, &out->local);
    return true;
}

bool kdExamplesLoad(KdDb *examples, int entry, const char *lang, KdExamples *out)
{
    memset(out, 0, sizeof(*out));
    sqlite3_stmt *stmt = kdDbStatement(examples, KD_SQL_EXAMPLES);
    out->arena = stmt ? kdArenaNew() : NULL;
    KdExample *items = out->arena ? kdArenaAlloc(out->arena, KD_EXAMPLES_MAX * sizeof(*items)) : NULL;
    if (!items) {
        kdExamplesFree(out);
        return false;
    }
    sqlite3_bind_int(stmt, 1, entry);
    sqlite3_bind_int(stmt, 2, KD_EXAMPLES_MAX);
    int step;
    bool good = true;
    while (good && (step = sqlite3_step(stmt)) == SQLITE_ROW && out->count < KD_EXAMPLES_MAX)
        good = readExample(examples, stmt, lang ? lang : "", out->arena, &items[out->count++]);
    sqlite3_reset(stmt);
    out->items = items;
    if (good && step == SQLITE_DONE)
        return true;
    kdExamplesFree(out);
    return false;
}

void kdExamplesFree(KdExamples *examples)
{
    kdArenaFree(examples->arena);
    memset(examples, 0, sizeof(*examples));
}

static bool hasTag(const KdDb *db, KdNumbers tags, const char *code)
{
    for (int i = 0; i < tags.count; i++) {
        const KdTag *tag = kdDbTag(db, tags.items[i]);
        if (tag && strcmp(tag->code, code) == 0)
            return true;
    }
    return false;
}

static const char *firstShown(const KdDb *db, const KdWordForm *forms, int count, const char *search_only)
{
    for (int i = 0; i < count; i++)
        if (!hasTag(db, forms[i].info, search_only))
            return forms[i].text;
    return NULL;
}

const char *kdEntryHead(const KdDb *core, const KdEntry *entry)
{
    return firstShown(core, entry->kanji, entry->kanji_count, "sK");
}

const char *kdEntryReading(const KdDb *core, const KdEntry *entry)
{
    const char *reading = firstShown(core, entry->kana, entry->kana_count, "sk");
    return reading ? reading : entry->kana_count ? entry->kana[0].text : "";
}

bool kdEntryUsuallyKana(const KdDb *core, const KdEntry *entry)
{
    return entry->sense_count > 0 && hasTag(core, entry->senses[0].misc, "uk");
}

void kdEntrySummary(const KdEntry *entry, char *out, size_t size)
{
    size_t used = 0;
    if (size == 0)
        return;
    out[0] = 0;
    for (int s = 0; s < entry->sense_count && s < SUMMARY_SENSES; s++)
        for (int g = 0; g < entry->senses[s].gloss_count && used + 1 < size; g++) {
            const char *between = used == 0 ? "" : g == 0 ? "; " : ", ";
            used += kdCopy(out + used, size - used, between, strlen(between));
            const char *text = entry->senses[s].glosses[g].text;
            used += kdCopy(out + used, size - used, text, strlen(text));
        }
}
