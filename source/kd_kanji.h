// Kanji: their data, finding them by reading or components, and the strokes to draw.
#pragma once

#include "kd_entry.h"

#define KD_COMPONENTS_MAX 300
#define KD_KANJI_HITS_MAX 400
#define KD_DRAWING_SIZE 109.0f  // The side of KanjiVG's drawings.

typedef struct {
    KdArena *arena;
    uint32_t cp;
    int grade, strokes, frequency, old_jlpt, radical;  // 0: none. old_jlpt: of the test before 2010.
    int jlpt;  // Estimated: 5 (N5) to 1; 0: none.
    KdTexts on, kun, names, meanings;
    const char *parts;  // Its components, one after the other.
} KdKanji;

// As KanjiVG's components: the strokes are cubic curves.
typedef struct {
    float x, y;
} KdPoint;

typedef struct {
    const KdPoint *points;  // The start, then three for each curve.
    int curve_count;
} KdStroke;

typedef struct {
    KdArena *arena;
    const KdStroke *strokes;
    int count;
} KdDrawing;

typedef struct {
    const char *part;   // What kanji lists name it by.
    const char *shape;  // What to show.
    int strokes;
    const uint32_t *members;  // Sorted.
    int member_count;
} KdComponent;

typedef struct {
    KdArena *arena;
    KdComponent items[KD_COMPONENTS_MAX];
    int count;
} KdComponents;

// What orders a list of kanji.
typedef struct {
    uint32_t cp;
    uint16_t frequency;  // Its place among the commonest; 0: not among them.
    uint8_t strokes, grade;
} KdKanjiInfo;

// Every kanji, by its number (free it). NULL if they can't be read.
KdKanjiInfo *kdKanjiInfos(KdDb *core, int *count);
const KdKanjiInfo *kdKanjiInfo(const KdKanjiInfo *infos, int count, uint32_t cp);
// Puts kanji in order: the commonest, then those taught at school, then by strokes.
void kdKanjiSort(const KdKanjiInfo *infos, int count, uint32_t *kanji, int kanji_count);

bool kdKanjiLoad(KdDb *core, uint32_t cp, KdKanji *out);
void kdKanjiFree(KdKanji *kanji);
// Its Spanish meanings, from the Spanish package; free them with kdEntryFree (they're one sense's glosses).
bool kdKanjiLoadSpanish(KdDb *spanish, uint32_t cp, KdEntry *out);

bool kdDrawingLoad(KdDb *core, uint32_t cp, KdDrawing *out);
// The drawing in a column of a row.
bool kdDrawingRead(KdDb *core, sqlite3_stmt *row, int column, KdDrawing *out);
void kdDrawingFree(KdDrawing *drawing);

// The kanji with a reading (a key, kdNormalize): how many of them in out.
int kdKanjiByReading(KdDb *core, const char *key, uint32_t out[KD_KANJI_HITS_MAX]);
// The words written with a kanji, the commonest first.
int kdKanjiWords(KdDb *core, uint32_t cp, int *entries, int max);

bool kdComponentsLoad(KdDb *core, KdComponents *out);
void kdComponentsFree(KdComponents *components);
// The kanji with all the chosen components, and in possible[i] whether choosing i too leaves any.
// With nothing chosen: no kanji, and everything possible.
int kdKanjiByComponents(const KdComponents *components, const bool *chosen, uint32_t out[KD_KANJI_HITS_MAX],
                        bool *possible);
