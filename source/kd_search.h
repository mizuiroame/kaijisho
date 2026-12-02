// Finding words: Japanese text (also conjugated), romaji, and English or Spanish glosses.
#pragma once

#include "kd_db.h"
#include "kd_deinflect.h"

#define KD_HITS_MAX 100
#define KD_LOOKUP_CHARS 24  // Of the text looked up from a place (a word under the finger).

typedef enum {
    KD_MATCH_EXACT,
    KD_MATCH_INFLECTED,
    KD_MATCH_PREFIX,
    KD_MATCH_GLOSS,
    KD_MATCH_NAME,  // A proper name (kd_names.h), after the words: its entry is the name's number.
} KdMatch;

typedef struct {
    int entry;
    KdMatch match;
    int rank;
    int matched;  // kdLookupAt: the bytes of the text that are the word.
    int trace_count;
    uint8_t trace[KD_TRACE_MAX];  // The conjugations, from the dictionary form outwards (kdTransformName).
} KdHit;

typedef struct {
    KdHit items[KD_HITS_MAX];
    int count;
    bool more;     // There were more.
    bool stopped;  // It was stopped (kdDbSetStop) or the database failed: not complete.
} KdHits;

// What these functions work with; one per thread.
typedef struct KdSearch KdSearch;
KdSearch *kdSearchNew(void);
void kdSearchFree(KdSearch *search);

// Words written or read as text, then those it's a conjugation of, then those that start with it.
void kdSearchJapanese(KdSearch *search, KdDb *core, const char *text, KdHits *out);
// The same with text in romaji; none when it isn't.
void kdSearchRomaji(KdSearch *search, KdDb *core, const char *text, KdHits *out);
// Words with all the text's words in a gloss, in the language of db (core: English; Spanish package: Spanish).
void kdSearchGloss(KdDb *db, const char *text, KdHits *out);
// The words that start the text, the longest first, as when a word is touched in a book.
void kdLookupAt(KdSearch *search, KdDb *core, const char *text, KdHits *out);

// For the files of the searches: the hit of a word, NULL if it isn't there; adding one, NULL when it's already
// there or there's no room; and the next row, false at the end or when it fails (the hits aren't complete then).
KdHit *kdFindHit(KdHits *hits, int entry);
KdHit *kdAddHit(KdHits *hits, int entry, KdMatch match, int rank);
bool kdNextRow(sqlite3_stmt *stmt, KdHits *hits);
