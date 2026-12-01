// Characters written by hand, found among KanjiVG's drawings. Strokes may come in another order or direction, be
// joined, or be too many or too few. Nothing is learned nor kept: an ink is compared with each drawing.
#pragma once

#include "kd_kanji.h"

#define KD_INK_STROKES 40
#define KD_INK_POINTS 160   // Of a stroke.
#define KD_HAND_HITS 24

typedef struct {
    KdPoint points[KD_INK_POINTS];
    int count;
} KdInkStroke;

// What was written, in any units; y goes down.
typedef struct {
    KdInkStroke strokes[KD_INK_STROKES];
    int count;
} KdInk;

typedef struct {
    uint32_t cp;
    float cost;  // 0: the drawing itself.
} KdHandHit;

typedef struct KdHand KdHand;

// Adds a point to the ink's last stroke, unless it's too near the one before (or the stroke is full: every other
// point is then dropped, to go on). spacing: the least distance between two.
void kdInkAdd(KdInk *ink, float x, float y, float spacing);
// Begins a stroke; false when there are too many.
bool kdInkBegin(KdInk *ink, float x, float y);

// The drawings of kana and kanji, read from the database (about 2 MB in memory). infos: to prefer the common ones;
// may be NULL. NULL when they can't be read. Nothing changes it after, so any thread can recognize with it.
KdHand *kdHandNew(KdDb *core, const KdKanjiInfo *infos, int info_count);
void kdHandFree(KdHand *hand);
int kdHandCount(const KdHand *hand);
// The likeliest characters, the best first: how many.
int kdHandRecognize(const KdHand *hand, const KdInk *ink, KdHandHit out[KD_HAND_HITS]);
