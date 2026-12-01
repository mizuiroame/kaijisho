// Recognizing what's written by hand, with the fixture's one drawing; how well is test_hand.py's.
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "kd_hand.h"

static void testInk(void)
{
    static KdInk ink;
    ink.count = 0;
    kdInkAdd(&ink, 1, 1, 1);  // Without a stroke begun: nothing.
    CHECK(ink.count == 0);
    CHECK(kdInkBegin(&ink, 0, 0));
    kdInkAdd(&ink, 0.5f, 0, 2);  // Too near.
    CHECK(ink.strokes[0].count == 1);
    for (int i = 1; i < 2000; i++)
        kdInkAdd(&ink, (float)i * 3, 0, 2);
    const KdInkStroke *s = &ink.strokes[0];
    CHECK(s->count <= KD_INK_POINTS && s->points[0].x == 0 && s->points[s->count - 1].x > 3 * 1900);
    for (int i = 1; i < KD_INK_STROKES; i++)
        CHECK(kdInkBegin(&ink, 0, 0));
    CHECK(!kdInkBegin(&ink, 0, 0) && ink.count == KD_INK_STROKES);
}

// The drawing's own points as ink.
static void inkOf(const KdDrawing *d, KdInk *ink)
{
    ink->count = 0;
    for (int s = 0; s < d->count; s++) {
        const KdPoint *p = d->strokes[s].points;
        kdInkBegin(ink, p[0].x * 4, p[0].y * 4);
        for (int i = 1; i <= d->strokes[s].curve_count * 3; i++)
            kdInkAdd(ink, p[i].x * 4, p[i].y * 4, 0.1f);
    }
}

void testHand(void)
{
    static KdInk ink;
    KdDbStatus status;
    KdHandHit hits[KD_HAND_HITS];
    testInk();
    KdDb *core = kdDbOpen(FIXTURES "/kd2-core-20261201.db", KD_PACKAGE_CORE, &status);
    int count = 0;
    KdKanjiInfo *infos = kdKanjiInfos(core, &count);
    KdHand *hand = kdHandNew(core, infos, count);
    CHECK(hand && kdHandCount(hand) == 1);
    KdDrawing d;
    CHECK(kdDrawingLoad(core, 0x98DF, &d));
    inkOf(&d, &ink);
    CHECK(kdHandRecognize(hand, &ink, hits) == 1 && hits[0].cp == 0x98DF && hits[0].cost < 0.3f);
    ink.count = 0;
    CHECK(kdHandRecognize(hand, &ink, hits) == 0);
    kdInkBegin(&ink, 5, 5);  // A dot.
    CHECK(kdHandRecognize(hand, &ink, hits) == 1 && isfinite(hits[0].cost));
    ink.strokes[0].points[0].x = NAN;
    CHECK(kdHandRecognize(hand, &ink, hits) <= 1);
    srand(3);
    for (int i = 0; i < 300; i++) {
        ink.count = 0;
        for (int s = rand() % (KD_INK_STROKES + 1); s > 0; s--) {
            kdInkBegin(&ink, (float)(rand() % 500), (float)(rand() % 500));
            for (int p = rand() % 30; p > 0; p--)
                kdInkAdd(&ink, (float)(rand() % 500), (float)(rand() % 500), 2);
        }
        int found = kdHandRecognize(hand, &ink, hits);
        CHECK(found == (ink.count ? 1 : 0) && (!found || isfinite(hits[0].cost)));
    }
    kdDrawingFree(&d);
    kdHandFree(hand);
    kdHandFree(NULL);
    free(infos);
    kdDbClose(core);
}
