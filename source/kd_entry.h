// A word, its Spanish and its examples, read from the packed records of the database.
#pragma once

#include "kd_db.h"

#define KD_EXAMPLES_MAX 64

typedef struct {
    const char *const *items;
    int count;
} KdTexts;

typedef struct {
    const uint32_t *items;
    int count;
} KdNumbers;

typedef struct {
    const char *text;
    bool common, no_kanji;  // no_kanji: not a reading of the kanji forms.
    KdNumbers restricted;   // The kanji forms it's a reading of; none: all.
    KdNumbers info;         // Tags.
} KdWordForm;

typedef enum {
    KD_GLOSS_PLAIN,
    KD_GLOSS_LITERAL,
    KD_GLOSS_FIGURATIVE,
    KD_GLOSS_EXPLANATION,
    KD_GLOSS_TRADEMARK,
} KdGlossKind;

typedef struct {
    KdGlossKind kind;
    const char *text;
} KdGloss;

typedef struct {
    const char *language;  // As "eng", "ger".
    const char *text;      // May be empty.
    bool wasei, partial;
} KdLoan;

typedef struct {
    KdNumbers pos, field, misc, dialect;  // Tags.
    KdNumbers only_kanji, only_kana;      // The forms it's for; none: all.
    KdTexts notes, see, opposite;
    const KdLoan *loans;
    int loan_count;
    const KdGloss *glosses;
    int gloss_count;
} KdSense;

typedef struct KdArena KdArena;

typedef struct {
    KdArena *arena;
    int id, rank;
    int jlpt;  // Estimated: 5 (N5, the easiest) to 1; 0: none.
    const KdWordForm *kanji, *kana;
    int kanji_count, kana_count;
    const KdSense *senses;
    int sense_count;
} KdEntry;

typedef struct {
    int id;
    const char *text, *author;  // Empty when there's none. CC BY: the author must be shown.
} KdSentence;

typedef struct {
    int sense;
    const char *word;  // As it is in the sentence.
    KdSentence japanese, english, spanish;
    KdSentence local;  // In the language asked for (Spanish too), if Tatoeba has it with an author; else empty.
} KdExample;

typedef struct {
    KdArena *arena;
    const KdExample *items;
    int count;
} KdExamples;

// False when the word isn't there or is damaged; entry is then empty. Free it with kdEntryFree.
bool kdEntryLoad(KdDb *core, int id, KdEntry *entry);
// The Spanish glosses of a word (senses only have glosses), from the Spanish package.
bool kdEntryLoadSpanish(KdDb *spanish, int id, KdEntry *entry);
void kdEntryFree(KdEntry *entry);

// lang: the app's language ("de", "es", "zh"...), for each example's local sentence; "" or "en" for none.
bool kdExamplesLoad(KdDb *examples, int entry, const char *lang, KdExamples *out);
void kdExamplesFree(KdExamples *examples);

// Whether the word is best written in kana, and what to show first: its first kanji form that isn't
// for search only (NULL: only kana) and its first reading.
const char *kdEntryHead(const KdDb *core, const KdEntry *entry);
const char *kdEntryReading(const KdDb *core, const KdEntry *entry);
bool kdEntryUsuallyKana(const KdDb *core, const KdEntry *entry);
// The glosses of the first senses in one line, cut at size.
void kdEntrySummary(const KdEntry *entry, char *out, size_t size);
