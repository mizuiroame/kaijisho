// SPDX-License-Identifier: AGPL-3.0-or-later
// Searches by meaning: the full text index gives the words, best first by what doesn't depend on
// the search (tools/kdb/gloss.py); then they're put in order by how well a gloss answers it.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kd_entry.h"
#include "kd_search.h"
#include "kd_text.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define GLOSS_ROWS 400  // A word can be there by several glosses.
#define GLOSS_FEW 5     // With fewer words, also those whose last one only starts so,
#define PREFIX_LETTERS 3  // when it has this many bytes: shorter ones start too many.
#define ORDERED 40      // The words that are looked at to put them in order; the others stay as they came.
// A row number is the cost, the entry and which of its glosses (tools/kdb/gloss.py).
#define KD_GLOSS_ENTRY_SHIFT 7
#define KD_GLOSS_ENTRY_MASK 0xFFFFFF
#define QUERY_WORDS_MAX 8
#define GLOSS_WORDS_MAX 32
#define WORD_SIZE 64
#define MATCH_QUERY_MAX 640
// The costs of a gloss as an answer.
#define CLASS_COST 60   // See GlossClass.
#define SENSE_COST 20   // Each sense after the first.
#define PLACE_COST 6    // Each gloss after the sense's first.
#define EXTRA_COST 12   // Each word that wasn't asked for.
#define ASIDE_COST 3    // Each word in parentheses: "to go (well)" is not quite "to go".
#define NO_GLOSS 10000

typedef enum {
    GLOSS_EXACT,    // Only what was asked for, parentheses apart.
    GLOSS_PHRASE,   // Those words together.
    GLOSS_WORDS,    // Those words in it.
    GLOSS_ASIDE,    // Some in parentheses.
} GlossClass;

typedef struct {
    char text[GLOSS_WORDS_MAX][WORD_SIZE];
    bool aside[GLOSS_WORDS_MAX];  // In parentheses.
    int count;
} Words;

typedef struct {
    Words words;
    bool leading;  // It had "to", an article...
    bool prefix;   // The last word only has to start so.
} Query;

// The letter without case nor accent, as unicode61 with remove_diacritics does with Latin letters.
static uint32_t foldLetter(uint32_t cp)
{
    static const char LATIN1[] = "aaaaaa\0ceeeeiiii\0nooooo\0\0uuuuy\0\0";  // U+00C0 on; 0: as it is.
    static const struct {
        uint16_t first, last;
        char letter;
    } LATIN_A[] = {{0x100, 0x105, 'a'}, {0x106, 0x10D, 'c'}, {0x112, 0x11B, 'e'}, {0x128, 0x131, 'i'},
                   {0x143, 0x148, 'n'}, {0x14C, 0x151, 'o'}, {0x15A, 0x161, 's'}, {0x168, 0x173, 'u'},
                   {0x179, 0x17E, 'z'}};
    if (cp >= 'A' && cp <= 'Z')
        return cp + 32;
    if (cp >= 0xC0 && cp <= 0xFF && cp != 0xD7 && cp != 0xF7) {
        uint32_t small = cp >= 0xE0 ? cp - 0x20 : cp;
        char letter = LATIN1[small - 0xC0];
        return letter ? (uint32_t)letter : cp == 0xFF ? 'y' : cp == 0xDF ? cp : small + 0x20;
    }
    for (size_t i = 0; i < COUNT(LATIN_A); i++)
        if (cp >= LATIN_A[i].first && cp <= LATIN_A[i].last)
            return (uint32_t)LATIN_A[i].letter;
    return cp;
}

static bool isWordCharacter(uint32_t cp)
{
    if (cp < 0x80)
        return (cp >= '0' && cp <= '9') || (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z');
    return (cp >= 0xC0 && cp != 0xD7 && cp != 0xF7 && cp < 0x2000) ||
           (cp >= 0x3040 && cp < 0xFF00 && cp != 0x30FB && cp != 0xFE0F) || (cp >= 0x20000 && cp < 0x40000);
}

// Splits text in words, folded; what doesn't fit is left out.
static void splitWords(const char *text, Words *out, int max)
{
    size_t size = strlen(text), used = 0;
    int depth = 0;
    out->count = 0;
    for (size_t at = 0; at <= size && out->count < max;) {
        uint32_t cp = 0;
        at += at < size ? (size_t)kdDecode(text + at, size - at, &cp) : 1;
        char bytes[4];
        size_t n = isWordCharacter(cp) ? (size_t)kdEncode(foldLetter(cp), bytes) : 0;
        if (n > 0) {
            if (used + n < WORD_SIZE) {
                memcpy(out->text[out->count] + used, bytes, n);
                used += n;
            }
            continue;
        }
        if (used > 0) {
            out->aside[out->count] = depth > 0;
            out->text[out->count++][used] = 0;
            used = 0;
        }
        depth += cp == '(' ? 1 : cp == ')' && depth > 0 ? -1 : 0;
    }
}

// "to eat" is looked for as "eat": those words are in too many glosses.
static bool isLeadingWord(const char *word, KdPackage package)
{
    static const char *const ENGLISH[] = {"to", "a", "an", "the"};
    static const char *const SPANISH[] = {"el", "la", "los", "las", "un", "una", "unos", "unas"};
    const char *const *list = package == KD_PACKAGE_SPANISH ? SPANISH : ENGLISH;
    size_t count = package == KD_PACKAGE_SPANISH ? COUNT(SPANISH) : COUNT(ENGLISH);
    for (size_t i = 0; i < count; i++)
        if (strcmp(word, list[i]) == 0)
            return true;
    return false;
}

// Takes the leading word off, if there are more. Whether there was one.
static bool dropLeading(Words *words, KdPackage package)
{
    if (words->count < 2 || words->aside[0] || !isLeadingWord(words->text[0], package))
        return false;
    memmove(words->text[0], words->text[1], (size_t)(words->count - 1) * WORD_SIZE);
    memmove(words->aside, words->aside + 1, (size_t)(words->count - 1) * sizeof(bool));
    words->count--;
    return true;
}

static bool sameWord(const Query *q, int i, const char *word)
{
    const char *wanted = q->words.text[i];
    return q->prefix && i == q->words.count - 1 ? strncmp(word, wanted, strlen(wanted)) == 0
                                                 : strcmp(word, wanted) == 0;
}

// Whether the query's words are together in the gloss, out of parentheses.
static bool hasPhrase(const Query *q, const Words *gloss)
{
    for (int start = 0; start + q->words.count <= gloss->count; start++) {
        int i = 0;
        while (i < q->words.count && !gloss->aside[start + i] && sameWord(q, i, gloss->text[start + i]))
            i++;
        if (i == q->words.count)
            return true;
    }
    return false;
}

// Whether the gloss is the query's words and no others: "Japanese (language)" is "Japanese language".
static bool isSame(const Query *q, const Words *gloss)
{
    if (gloss->count != q->words.count)
        return false;
    for (int i = 0; i < gloss->count; i++)
        if (!sameWord(q, i, gloss->text[i]))
            return false;
    return true;
}

// Whether all the query's words are in the gloss, in parentheses too or not.
static bool hasWords(const Query *q, const Words *gloss, bool aside)
{
    for (int i = 0; i < q->words.count; i++) {
        bool found = false;
        for (int g = 0; g < gloss->count && !found; g++)
            found = (aside || !gloss->aside[g]) && sameWord(q, i, gloss->text[g]);
        if (!found)
            return false;
    }
    return true;
}

static int glossCost(const Query *q, const char *text, KdPackage package)
{
    Words gloss;
    splitWords(text, &gloss, GLOSS_WORDS_MAX);
    bool leading = dropLeading(&gloss, package);
    if (!hasWords(q, &gloss, true))
        return NO_GLOSS;
    int outside = 0;
    for (int i = 0; i < gloss.count; i++)
        outside += !gloss.aside[i];
    bool phrase = hasPhrase(q, &gloss);
    bool exact = isSame(q, &gloss) || (phrase && outside == q->words.count);
    GlossClass class = GLOSS_ASIDE;
    if (exact && (leading || !q->leading))
        class = GLOSS_EXACT;
    else if (phrase)
        class = GLOSS_PHRASE;
    else if (hasWords(q, &gloss, false))
        class = GLOSS_WORDS;
    int extra = outside > q->words.count ? outside - q->words.count : 0;
    return CLASS_COST * (int)class + EXTRA_COST * extra + ASIDE_COST * (gloss.count - outside);
}

static int entryCost(const Query *q, const KdEntry *entry, KdPackage package)
{
    int best = NO_GLOSS;
    for (int s = 0; s < entry->sense_count; s++)
        for (int g = 0; g < entry->senses[s].gloss_count; g++) {
            int cost = glossCost(q, entry->senses[s].glosses[g].text, package) + SENSE_COST * s + PLACE_COST * g;
            best = cost < best ? cost : best;
        }
    return best + entry->rank;
}

static int compareHits(const void *a, const void *b)
{
    const KdHit *x = a, *y = b;
    if (x->rank != y->rank)
        return x->rank - y->rank;
    return x->entry < y->entry ? -1 : x->entry > y->entry;
}

static void putInOrder(KdDb *db, const Query *q, KdHits *out)
{
    KdPackage package = kdDbPackage(db);
    int count = out->count < ORDERED ? out->count : ORDERED;
    for (int i = 0; i < count && !out->stopped; i++) {
        KdEntry entry;
        bool good = package == KD_PACKAGE_SPANISH ? kdEntryLoadSpanish(db, out->items[i].entry, &entry)
                                                  : kdEntryLoad(db, out->items[i].entry, &entry);
        out->items[i].rank = good ? entryCost(q, &entry, package) : NO_GLOSS;
        kdEntryFree(&entry);
    }
    if (count > 1)
        qsort(out->items, (size_t)count, sizeof(KdHit), compareHits);
}

// "a" AND "b", the last with * when it may only start so. Words have no quotes.
static void matchQuery(const Query *q, char out[MATCH_QUERY_MAX])
{
    size_t used = 0;
    out[0] = 0;
    for (int i = 0; i < q->words.count; i++)
        used += (size_t)snprintf(out + used, MATCH_QUERY_MAX - used, "%s\"%s\"%s", i ? " AND " : "", q->words.text[i],
                                 q->prefix && i == q->words.count - 1 ? "*" : "");
}

static void runQuery(KdDb *db, const Query *q, KdHits *out)
{
    char match[MATCH_QUERY_MAX];
    matchQuery(q, match);
    sqlite3_stmt *stmt = kdDbStatement(db, KD_SQL_GLOSS);
    if (!stmt) {
        out->stopped = true;
        return;
    }
    sqlite3_bind_text(stmt, 1, match, -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 2, GLOSS_ROWS);
    int rows = 0;
    while (kdNextRow(stmt, out)) {
        rows++;
        int entry = (int)(sqlite3_column_int64(stmt, 0) >> KD_GLOSS_ENTRY_SHIFT & KD_GLOSS_ENTRY_MASK);
        kdAddHit(out, entry, KD_MATCH_GLOSS, NO_GLOSS);
    }
    out->more = out->more || rows == GLOSS_ROWS;
    sqlite3_reset(stmt);
}

void kdSearchGloss(KdDb *db, const char *text, KdHits *out)
{
    out->count = 0;
    out->more = out->stopped = false;
    Query q = {.prefix = false};
    splitWords(text, &q.words, QUERY_WORDS_MAX);
    q.leading = dropLeading(&q.words, kdDbPackage(db));
    if (q.words.count == 0)
        return;
    for (int i = 0; i < q.words.count; i++)
        q.words.aside[i] = false;
    runQuery(db, &q, out);
    bool can_start = strlen(q.words.text[q.words.count - 1]) >= PREFIX_LETTERS;
    if (out->count < GLOSS_FEW && can_start && !out->stopped) {
        q.prefix = true;
        runQuery(db, &q, out);
    }
    putInOrder(db, &q, out);
}
