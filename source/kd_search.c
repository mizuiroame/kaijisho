// SPDX-License-Identifier: AGPL-3.0-or-later
#include "kd_search.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kd_kana.h"
#include "kd_text.h"

#define LAST_CHARACTER "\xF4\x8F\xBF\xBF"  // Sorts after every other.
#define PREFIX_ROWS (KD_HITS_MAX * 2)      // A word can be there by two forms.
#define OTHER_KANA_PENALTY 40              // Katakana typed and not in the word, or the other way round.
#define STEP_PENALTY 4                     // Each conjugation step.

struct KdSearch {
    KdForms forms;
    char romaji[KD_ROMAJI_MAX][KD_WORD_MAX];
};

KdSearch *kdSearchNew(void)
{
    return malloc(sizeof(KdSearch));
}

void kdSearchFree(KdSearch *search)
{
    free(search);
}

KdHit *kdFindHit(KdHits *hits, int entry)
{
    for (int i = 0; i < hits->count; i++)
        if (hits->items[i].entry == entry)
            return &hits->items[i];
    return NULL;
}

KdHit *kdAddHit(KdHits *hits, int entry, KdMatch match, int rank)
{
    if (kdFindHit(hits, entry))
        return NULL;
    if (hits->count >= KD_HITS_MAX) {
        hits->more = true;
        return NULL;
    }
    KdHit *hit = &hits->items[hits->count++];
    *hit = (KdHit){.entry = entry, .match = match, .rank = rank};
    return hit;
}

bool kdNextRow(sqlite3_stmt *stmt, KdHits *hits)
{
    int step = sqlite3_step(stmt);
    if (step != SQLITE_ROW && step != SQLITE_DONE)
        hits->stopped = true;
    return step == SQLITE_ROW;
}

static bool hasKatakana(const char *text, size_t size)
{
    for (size_t at = 0; at < size;) {
        uint32_t cp;
        at += (size_t)kdDecode(text + at, size - at, &cp);
        if ((cp >= 0x30A1 && cp <= 0x30FA) || (cp >= 0xFF66 && cp <= 0xFF9D))
            return true;
    }
    return false;
}

// The words with the key of a form; conditions as kdClassMatches. matched: for the hits.
static void addForm(KdSearch *s, KdDb *core, int form, bool katakana, int matched, KdHits *out)
{
    const KdForm *f = &s->forms.forms[form];
    sqlite3_stmt *stmt = kdDbStatement(core, KD_SQL_FORM);
    if (!stmt) {
        out->stopped = true;
        return;
    }
    sqlite3_bind_text(stmt, 1, f->text, -1, SQLITE_STATIC);
    while (kdNextRow(stmt, out)) {
        uint32_t flags = (uint32_t)sqlite3_column_int(stmt, 1);
        if (!kdClassMatches(f->conditions, flags))
            continue;
        int rank = sqlite3_column_int(stmt, 2) + STEP_PENALTY * f->steps;
        if (katakana != ((flags & KD_FLAG_KATAKANA) != 0))
            rank += OTHER_KANA_PENALTY;
        KdHit *known = kdFindHit(out, sqlite3_column_int(stmt, 0));
        if (known && known->rank > rank && known->matched == matched && known->trace_count == f->steps)
            known->rank = rank;  // The same word by a better form.
        KdHit *hit = kdAddHit(out, sqlite3_column_int(stmt, 0), f->steps ? KD_MATCH_INFLECTED : KD_MATCH_EXACT, rank);
        if (hit) {
            hit->matched = matched;
            hit->trace_count = kdTrace(&s->forms, form, hit->trace);
        }
    }
    sqlite3_reset(stmt);
}

// 勉強した: 勉強 takes する, so it's the word. form ends in する.
static void addSuruNoun(KdSearch *s, KdDb *core, int form, bool katakana, int matched, KdHits *out)
{
    static const char SURU[] = "する";
    KdForm *f = &s->forms.forms[form];
    size_t size = strlen(f->text), suru = sizeof(SURU) - 1;
    if (size <= suru || strcmp(f->text + size - suru, SURU) != 0)
        return;
    char noun[KD_WORD_MAX];
    memcpy(noun, f->text, size - suru);
    noun[size - suru] = 0;
    sqlite3_stmt *stmt = kdDbStatement(core, KD_SQL_FORM);
    if (!stmt) {
        out->stopped = true;
        return;
    }
    sqlite3_bind_text(stmt, 1, noun, -1, SQLITE_STATIC);
    while (kdNextRow(stmt, out)) {
        uint32_t flags = (uint32_t)sqlite3_column_int(stmt, 1);
        if (!(flags & KD_FLAG_SURU_NOUN))
            continue;
        int rank = sqlite3_column_int(stmt, 2) + STEP_PENALTY * (f->steps + 1);
        if (katakana != ((flags & KD_FLAG_KATAKANA) != 0))
            rank += OTHER_KANA_PENALTY;
        KdHit *hit = kdAddHit(out, sqlite3_column_int(stmt, 0), KD_MATCH_INFLECTED, rank);
        if (hit) {
            hit->matched = matched;
            hit->trace_count = kdTrace(&s->forms, form, hit->trace);
        }
    }
    sqlite3_reset(stmt);
}

// Whether an earlier form had the same text and conditions (the same queries again).
static bool isRepeated(const KdForms *forms, int form)
{
    for (int i = 0; i < form; i++)
        if (forms->forms[i].conditions == forms->forms[form].conditions &&
            strcmp(forms->forms[i].text, forms->forms[form].text) == 0)
            return true;
    return false;
}

// The words of a key and of what it's a conjugation of.
static void addKey(KdSearch *s, KdDb *core, const char *key, bool katakana, int matched, KdHits *out)
{
    kdDeinflect(key, &s->forms);
    uint32_t suru = kdConditionBits("vs");
    for (int i = 0; i < s->forms.count && !out->stopped; i++) {
        uint32_t conditions = s->forms.forms[i].conditions;
        if (isRepeated(&s->forms, i) || (conditions != 0 && !kdClassMatches(conditions, ~0u)))
            continue;
        addForm(s, core, i, katakana, matched, out);
        if (conditions & suru || conditions == 0)
            addSuruNoun(s, core, i, katakana, matched, out);
    }
}

static int compareHits(const void *a, const void *b)
{
    const KdHit *x = a, *y = b;
    if (x->matched != y->matched)
        return y->matched - x->matched;
    if (x->match != y->match)
        return x->match < y->match ? -1 : 1;
    if (x->rank != y->rank)
        return x->rank - y->rank;
    return x->entry < y->entry ? -1 : x->entry > y->entry;
}

static void sortFrom(KdHits *hits, int first)
{
    if (hits->count - first > 1)
        qsort(hits->items + first, (size_t)(hits->count - first), sizeof(KdHit), compareHits);
}

// Adds the rows of a prefix's statement; whether there was any.
static bool addPrefixRows(sqlite3_stmt *stmt, KdHits *out)
{
    bool any = false;
    while (kdNextRow(stmt, out)) {
        any = true;
        kdAddHit(out, sqlite3_column_int(stmt, 0), KD_MATCH_PREFIX, sqlite3_column_int(stmt, 2));
    }
    sqlite3_reset(stmt);
    return any;
}

static void addPrefix(KdDb *core, const char *key, KdHits *out)
{
    sqlite3_stmt *stmt = kdDbStatement(core, KD_SQL_PREFIX_TOP);
    if (!stmt || out->stopped) {
        out->stopped = true;
        return;
    }
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_STATIC);
    if (addPrefixRows(stmt, out)) {
        out->more = true;  // Listed prefixes have more words than the list.
        return;
    }
    stmt = kdDbStatement(core, KD_SQL_PREFIX);
    if (!stmt || out->stopped) {
        out->stopped = true;
        return;
    }
    char upper[KD_WORD_MAX + sizeof(LAST_CHARACTER)];
    snprintf(upper, sizeof(upper), "%s%s", key, LAST_CHARACTER);
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, upper, -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 3, PREFIX_ROWS);
    addPrefixRows(stmt, out);
}

static void clear(KdHits *out)
{
    out->count = 0;
    out->more = out->stopped = false;
}

void kdSearchJapanese(KdSearch *search, KdDb *core, const char *text, KdHits *out)
{
    char key[KD_WORD_MAX];
    clear(out);
    if (kdNormalize(text, strlen(text), key) == 0)
        return;
    addKey(search, core, key, hasKatakana(text, strlen(text)), 0, out);
    sortFrom(out, 0);
    addPrefix(core, key, out);
}

void kdSearchRomaji(KdSearch *search, KdDb *core, const char *text, KdHits *out)
{
    clear(out);
    int readings = kdRomajiToKana(text, search->romaji);
    char key[KD_ROMAJI_MAX][KD_WORD_MAX];
    for (int i = 0; i < readings; i++)
        if (kdNormalize(search->romaji[i], strlen(search->romaji[i]), key[i]) == 0)
            key[i][0] = 0;
    // Romaji doesn't tell hiragana from katakana: hiragana words go first, no worse than by rank.
    for (int i = 0; i < readings && !out->stopped; i++)
        if (key[i][0])
            addKey(search, core, key[i], false, 0, out);
    sortFrom(out, 0);
    for (int i = 0; i < readings && !out->stopped; i++)
        if (key[i][0])
            addPrefix(core, key[i], out);
}

void kdLookupAt(KdSearch *search, KdDb *core, const char *text, KdHits *out)
{
    size_t size = strlen(text), ends[KD_LOOKUP_CHARS];
    int count = 0;
    clear(out);
    for (size_t at = 0; at < size && count < KD_LOOKUP_CHARS;) {
        uint32_t cp;
        at += (size_t)kdDecode(text + at, size - at, &cp);
        ends[count++] = at;
    }
    for (int i = count - 1; i >= 0 && !out->stopped; i--) {
        char key[KD_WORD_MAX];
        if (kdNormalize(text, ends[i], key) > 0)
            addKey(search, core, key, hasKatakana(text, ends[i]), (int)ends[i], out);
    }
    sortFrom(out, 0);
}
