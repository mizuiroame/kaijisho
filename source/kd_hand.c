// SPDX-License-Identifier: AGPL-3.0-or-later
// Two steps: a coarse one by where the ink goes in which direction, whatever the strokes, keeps a few hundred
// drawings; then their strokes are matched one by one, in any order, and also in order with some joined.
#include "kd_hand.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "kd_text.h"

#define SAMPLES 8            // Points kept of each stroke.
#define CURVE_STEPS 6        // Points of each of a drawing's curves, before that.
#define RAW_MAX 512
#define CELLS 4              // The coarse step's grid, each way,
#define DIRECTIONS 4         // and its directions.
#define FEATURES (CELLS * CELLS * DIRECTIONS)
#define FEATURE_SCALE 2000.0f
#define FINE 260             // Drawings that the second step looks at.
#define COUNT_PENALTY 14     // Of the coarse step, for each stroke of difference past the first two.
#define UNIT 120.0f          // A character's side, in a template's coordinates (int8_t).
#define THIN 0.35f           // A side shorter than this of the other isn't stretched.
#define MISSING_COST 0.30f   // Of a stroke without its other.
#define REVERSED_COST 0.05f
#define JOIN_COST 0.04f      // Of each join between strokes.
#define JOINS 3              // Strokes joined in one, at most.
#define ORDER_COST 0.05f     // Of all the strokes in the opposite order.
#define COARSE_WEIGHT 0.00010f
#define COMMON_BONUS 0.012f
#define SCHOOL_BONUS 0.006f

typedef struct {
    int8_t x[SAMPLES], y[SAMPLES];
} Stroke;

typedef struct {
    uint32_t cp;
    int first, count;  // Of the strokes.
    float bonus;
    uint8_t features[FEATURES];
} Template;

struct KdHand {
    Template *templates;
    int count, room;
    Stroke *strokes;
    int stroke_count, stroke_room;
};

// --- Ink ---

bool kdInkBegin(KdInk *ink, float x, float y)
{
    if (ink->count >= KD_INK_STROKES)
        return false;
    KdInkStroke *s = &ink->strokes[ink->count++];
    s->points[0] = (KdPoint){x, y};
    s->count = 1;
    return true;
}

void kdInkAdd(KdInk *ink, float x, float y, float spacing)
{
    if (ink->count == 0)
        return;
    KdInkStroke *s = &ink->strokes[ink->count - 1];
    const KdPoint *last = &s->points[s->count - 1];
    if (hypotf(x - last->x, y - last->y) < spacing)
        return;
    if (s->count == KD_INK_POINTS) {
        for (int i = 1; i < KD_INK_POINTS / 2; i++)
            s->points[i] = s->points[i * 2];
        s->count = KD_INK_POINTS / 2;
    }
    s->points[s->count++] = (KdPoint){x, y};
}

// --- A character in its normal form ---

// Points at equal distances along a line.
static void resample(const KdPoint *points, int count, KdPoint out[SAMPLES])
{
    float total = 0;
    for (int i = 1; i < count; i++)
        total += hypotf(points[i].x - points[i - 1].x, points[i].y - points[i - 1].y);
    int at = 1;
    float before = 0;  // The length up to points[at - 1].
    for (int s = 0; s < SAMPLES; s++) {
        float wanted = total * (float)s / (SAMPLES - 1);
        while (at < count - 1) {
            float length = hypotf(points[at].x - points[at - 1].x, points[at].y - points[at - 1].y);
            if (before + length >= wanted)
                break;
            before += length;
            at++;
        }
        if (count < 2) {
            out[s] = points[0];
            continue;
        }
        float length = hypotf(points[at].x - points[at - 1].x, points[at].y - points[at - 1].y);
        float t = length > 0 ? (wanted - before) / length : 0;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        out[s].x = points[at - 1].x + (points[at].x - points[at - 1].x) * t;
        out[s].y = points[at - 1].y + (points[at].y - points[at - 1].y) * t;
    }
}

typedef struct {
    KdPoint points[KD_INK_STROKES][SAMPLES];  // In a square of side 1 around 0.
    int count;
} Shape;

typedef struct {
    float left, top, right, bottom;
} Box;

static void grow(Box *b, const KdPoint *points, int count)
{
    for (int i = 0; i < count; i++) {
        b->left = fminf(b->left, points[i].x);
        b->right = fmaxf(b->right, points[i].x);
        b->top = fminf(b->top, points[i].y);
        b->bottom = fmaxf(b->bottom, points[i].y);
    }
}

// Moves and stretches the shape to its square; a thin one (一) keeps thin.
static void normalize(Shape *shape, const Box *b)
{
    float w = b->right - b->left, h = b->bottom - b->top, size = fmaxf(w, h);
    float sx = fmaxf(w, THIN * size), sy = fmaxf(h, THIN * size);
    float cx = (b->left + b->right) / 2, cy = (b->top + b->bottom) / 2;
    sx = sx > 0 ? sx : 1;
    sy = sy > 0 ? sy : 1;
    for (int s = 0; s < shape->count; s++)
        for (int i = 0; i < SAMPLES; i++) {
            shape->points[s][i].x = (shape->points[s][i].x - cx) / sx;
            shape->points[s][i].y = (shape->points[s][i].y - cy) / sy;
        }
}

// Adds a short line to the features: its length shared among the near cells and directions.
static void addSegment(float features[FEATURES], KdPoint a, KdPoint b)
{
    float dx = b.x - a.x, dy = b.y - a.y, length = hypotf(dx, dy);
    if (!(length > 0) || length > 1e6f)  // Nothing, or not a number.
        return;
    float angle = atan2f(dy, dx) / (float)M_PI * DIRECTIONS;  // Either way along it is the same.
    angle = angle < 0 ? angle + DIRECTIONS : angle;
    float gx = ((a.x + b.x) / 2 + 0.5f) * CELLS - 0.5f, gy = ((a.y + b.y) / 2 + 0.5f) * CELLS - 0.5f;
    int x0 = (int)floorf(gx), y0 = (int)floorf(gy), d0 = (int)floorf(angle);
    float fx = gx - (float)x0, fy = gy - (float)y0, fd = angle - (float)d0;
    for (int i = 0; i < 8; i++) {
        int x = x0 + (i & 1), y = y0 + (i >> 1 & 1), d = (d0 + (i >> 2)) % DIRECTIONS;
        x = x < 0 ? 0 : x >= CELLS ? CELLS - 1 : x;
        y = y < 0 ? 0 : y >= CELLS ? CELLS - 1 : y;
        float weight = (i & 1 ? fx : 1 - fx) * (i >> 1 & 1 ? fy : 1 - fy) * (i >> 2 ? fd : 1 - fd);
        features[(y * CELLS + x) * DIRECTIONS + d] += length * weight;
    }
}

static void shapeFeatures(const Shape *shape, uint8_t out[FEATURES])
{
    float features[FEATURES] = {0}, total = 0;
    for (int s = 0; s < shape->count; s++)
        for (int i = 1; i < SAMPLES; i++)
            addSegment(features, shape->points[s][i - 1], shape->points[s][i]);
    for (int i = 0; i < FEATURES; i++)
        total += features[i];
    for (int i = 0; i < FEATURES; i++) {
        float v = total > 0 ? features[i] / total * FEATURE_SCALE : 0;
        out[i] = (uint8_t)(v > 255 ? 255 : v);
    }
}

// --- The templates ---

// A drawing's stroke as a line of points: how many.
static int flatten(const KdStroke *stroke, KdPoint out[RAW_MAX])
{
    int count = 0;
    out[count++] = stroke->points[0];
    for (int c = 0; c < stroke->curve_count; c++) {
        const KdPoint *p = &stroke->points[c * 3];
        for (int i = 1; i <= CURVE_STEPS && count < RAW_MAX; i++) {
            float t = (float)i / CURVE_STEPS, u = 1 - t;
            float k0 = u * u * u, k1 = 3 * u * u * t, k2 = 3 * u * t * t, k3 = t * t * t;
            out[count++] = (KdPoint){k0 * p[0].x + k1 * p[1].x + k2 * p[2].x + k3 * p[3].x,
                                     k0 * p[0].y + k1 * p[1].y + k2 * p[2].y + k3 * p[3].y};
        }
    }
    return count;
}

static bool shapeOfDrawing(const KdDrawing *d, Shape *shape)
{
    Box box = {1e9f, 1e9f, -1e9f, -1e9f};
    KdPoint raw[RAW_MAX];
    if (d->count < 1 || d->count > KD_INK_STROKES)
        return false;
    for (int s = 0; s < d->count; s++) {
        int count = flatten(&d->strokes[s], raw);
        grow(&box, raw, count);
        resample(raw, count, shape->points[s]);
    }
    shape->count = d->count;
    normalize(shape, &box);
    return true;
}

static int8_t pack(float v)
{
    v *= UNIT;
    return (int8_t)(v > 127 ? 127 : v < -127 ? -127 : lroundf(v));
}

static void *roomFor(void *items, int count, int *room, size_t size)
{
    if (count < *room)
        return items;
    int more = *room ? *room * 2 : 1024;
    void *grown = realloc(items, (size_t)more * size);
    if (grown)
        *room = more;
    return grown;
}

static bool addTemplate(KdHand *h, uint32_t cp, const Shape *shape, float bonus)
{
    Template *templates = roomFor(h->templates, h->count, &h->room, sizeof(Template));
    if (!templates)
        return false;
    h->templates = templates;
    Template *t = &templates[h->count];
    *t = (Template){.cp = cp, .first = h->stroke_count, .count = shape->count, .bonus = bonus};
    shapeFeatures(shape, t->features);
    for (int s = 0; s < shape->count; s++) {
        Stroke *strokes = roomFor(h->strokes, h->stroke_count, &h->stroke_room, sizeof(Stroke));
        if (!strokes)
            return false;
        h->strokes = strokes;
        Stroke *to = &strokes[h->stroke_count++];
        for (int i = 0; i < SAMPLES; i++) {
            to->x[i] = pack(shape->points[s][i].x);
            to->y[i] = pack(shape->points[s][i].y);
        }
    }
    h->count++;
    return true;
}

static float bonusOf(uint32_t cp, const KdKanjiInfo *infos, int info_count)
{
    if (kdIsKana(cp))
        return COMMON_BONUS;
    const KdKanjiInfo *info = kdKanjiInfo(infos, info_count, cp);
    return !info ? 0 : info->frequency ? COMMON_BONUS : info->grade ? SCHOOL_BONUS : 0;
}

KdHand *kdHandNew(KdDb *core, const KdKanjiInfo *infos, int info_count)
{
    KdHand *h = calloc(1, sizeof(*h));
    sqlite3_stmt *stmt = kdDbStatement(core, KD_SQL_STROKES_ALL);
    Shape *shape = malloc(sizeof(*shape));
    int step = SQLITE_DONE;
    bool good = h && stmt && shape;
    while (good && (step = sqlite3_step(stmt)) == SQLITE_ROW) {
        uint32_t cp = (uint32_t)sqlite3_column_int64(stmt, 0);
        KdDrawing d;
        if (!kdIsJapanese(cp))
            continue;
        good = kdDrawingRead(core, stmt, 1, &d);
        if (good && shapeOfDrawing(&d, shape))
            good = addTemplate(h, cp, shape, bonusOf(cp, infos, info_count));
        kdDrawingFree(&d);
    }
    if (stmt)
        sqlite3_reset(stmt);
    free(shape);
    if (good && step == SQLITE_DONE && h->count > 0)
        return h;
    kdHandFree(h);
    return NULL;
}

void kdHandFree(KdHand *hand)
{
    if (!hand)
        return;
    free(hand->templates);
    free(hand->strokes);
    free(hand);
}

int kdHandCount(const KdHand *hand)
{
    return hand->count;
}

// --- Matching ---

// Two strokes: the mean distance between their points, either way along.
static float strokeCost(const KdPoint a[SAMPLES], const KdPoint b[SAMPLES])
{
    float forward = 0, backward = 0;
    for (int i = 0; i < SAMPLES; i++) {
        const KdPoint *r = &b[SAMPLES - 1 - i];
        forward += sqrtf((a[i].x - b[i].x) * (a[i].x - b[i].x) + (a[i].y - b[i].y) * (a[i].y - b[i].y));
        backward += sqrtf((a[i].x - r->x) * (a[i].x - r->x) + (a[i].y - r->y) * (a[i].y - r->y));
    }
    forward /= SAMPLES;
    backward = backward / SAMPLES + REVERSED_COST;
    return forward < backward ? forward : backward;
}

typedef struct {
    Shape ink, drawing;
    uint8_t features[FEATURES];
    float cost[KD_INK_STROKES + 1][KD_INK_STROKES + 1];
    float table[KD_INK_STROKES + 1][KD_INK_STROKES + 1];
} Match;

static void unpack(const KdHand *h, const Template *t, Shape *out)
{
    out->count = t->count;
    for (int s = 0; s < t->count; s++)
        for (int i = 0; i < SAMPLES; i++) {
            const Stroke *from = &h->strokes[t->first + s];
            out->points[s][i] = (KdPoint){(float)from->x[i] / UNIT, (float)from->y[i] / UNIT};
        }
}

// The cheapest pairing of rows with columns of a square matrix (the Hungarian method): row_of[column].
static void assign(const Match *m, int n, int row_of[KD_INK_STROKES + 1])
{
    float u[KD_INK_STROKES + 2] = {0}, v[KD_INK_STROKES + 2] = {0};
    int way[KD_INK_STROKES + 2] = {0}, p[KD_INK_STROKES + 2] = {0};  // From 1; 0 is none.
    for (int i = 1; i <= n; i++) {
        float least[KD_INK_STROKES + 2];
        bool used[KD_INK_STROKES + 2] = {false};
        int j0 = 0;
        p[0] = i;
        for (int j = 0; j <= n; j++)
            least[j] = INFINITY;
        do {
            int i0 = p[j0], j1 = 0;
            float delta = INFINITY;
            used[j0] = true;
            for (int j = 1; j <= n; j++) {
                if (used[j])
                    continue;
                float reduced = m->cost[i0 - 1][j - 1] - u[i0] - v[j];
                if (reduced < least[j]) {
                    least[j] = reduced;
                    way[j] = j0;
                }
                if (least[j] < delta) {
                    delta = least[j];
                    j1 = j;
                }
            }
            if (j1 == 0)  // Not a number somewhere: it can't go on.
                break;
            for (int j = 0; j <= n; j++) {
                if (used[j]) {
                    u[p[j]] += delta;
                    v[j] -= delta;
                } else {
                    least[j] -= delta;
                }
            }
            j0 = j1;
        } while (p[j0] != 0);
        for (; j0; j0 = way[j0])
            p[j0] = p[way[j0]];
    }
    for (int j = 1; j <= n; j++)
        row_of[j - 1] = p[j] - 1;
}

// Strokes paired in any order: their mean cost, and a little for the order.
static float freeCost(Match *m)
{
    int rows = m->ink.count, columns = m->drawing.count, n = rows > columns ? rows : columns;
    int row_of[KD_INK_STROKES + 1];
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            m->cost[i][j] = i < rows && j < columns ? strokeCost(m->ink.points[i], m->drawing.points[j]) : MISSING_COST;
    assign(m, n, row_of);
    float total = 0;
    int turned = 0, pairs = 0;
    for (int j = 0; j < n; j++) {
        total += row_of[j] >= 0 ? m->cost[row_of[j]][j] : MISSING_COST;
        for (int k = j + 1; k < columns && j < columns; k++, pairs++)
            turned += row_of[k] < row_of[j];
    }
    return total / (float)n + (pairs ? ORDER_COST * (float)turned / (float)pairs : 0);
}

// Strokes first to first + count - 1 of a shape as a single one.
static void join(const Shape *s, int first, int count, KdPoint out[SAMPLES])
{
    KdPoint points[JOINS * SAMPLES];
    memcpy(points, s->points[first], (size_t)count * sizeof(s->points[0]));
    resample(points, count * SAMPLES, out);
}

// Strokes in order, with some of the longer one's joined. Infinite when there's nothing to join.
static float joinedCost(Match *m)
{
    const Shape *few = &m->ink, *many = &m->drawing;
    if (few->count > many->count) {
        few = &m->drawing;
        many = &m->ink;
    }
    if (few->count == many->count || few->count * JOINS < many->count)
        return INFINITY;
    for (int i = 0; i <= few->count; i++)
        for (int j = 0; j <= many->count; j++)
            m->table[i][j] = INFINITY;
    m->table[0][0] = 0;
    for (int j = 1; j <= many->count; j++)
        for (int k = 1; k <= JOINS && k <= j; k++) {
            KdPoint joined[SAMPLES];
            join(many, j - k, k, joined);
            for (int i = 1; i <= few->count; i++) {
                float before = m->table[i - 1][j - k];
                if (before == INFINITY)
                    continue;
                float total = before + strokeCost(few->points[i - 1], joined) * (float)k + JOIN_COST * (float)(k - 1);
                if (total < m->table[i][j])
                    m->table[i][j] = total;
            }
        }
    return m->table[few->count][many->count] / (float)many->count;
}

typedef struct {
    int index, distance;
} Coarse;

static int compareCoarse(const void *a, const void *b)
{
    const Coarse *x = a, *y = b;
    return x->distance != y->distance ? x->distance - y->distance : x->index - y->index;
}

static int coarseDistance(const uint8_t a[FEATURES], const Template *t, int strokes)
{
    int distance = 0, difference = abs(t->count - strokes);
    for (int i = 0; i < FEATURES; i++)
        distance += abs(a[i] - t->features[i]);
    return distance + (difference > 2 ? (difference - 2) * COUNT_PENALTY : 0);
}

static int compareHits(const void *a, const void *b)
{
    const KdHandHit *x = a, *y = b;
    return x->cost != y->cost ? (x->cost < y->cost ? -1 : 1) : x->cp < y->cp ? -1 : x->cp > y->cp;
}

static void shapeOfInk(const KdInk *ink, Shape *shape)
{
    Box box = {1e9f, 1e9f, -1e9f, -1e9f};
    shape->count = 0;
    for (int s = 0; s < ink->count && s < KD_INK_STROKES; s++) {
        if (ink->strokes[s].count < 1)
            continue;
        grow(&box, ink->strokes[s].points, ink->strokes[s].count);
        resample(ink->strokes[s].points, ink->strokes[s].count, shape->points[shape->count++]);
    }
    if (shape->count)
        normalize(shape, &box);
}

static float fineCost(const KdHand *hand, Match *m, const Coarse *c)
{
    const Template *t = &hand->templates[c->index];
    unpack(hand, t, &m->drawing);
    float cost = freeCost(m), joined = joinedCost(m);
    cost = joined < cost ? joined : cost;
    return cost + COARSE_WEIGHT * (float)c->distance - t->bonus;
}

int kdHandRecognize(const KdHand *hand, const KdInk *ink, KdHandHit out[KD_HAND_HITS])
{
    Match *m = malloc(sizeof(*m));
    Coarse *coarse = malloc((size_t)hand->count * sizeof(*coarse));
    KdHandHit *hits = malloc(FINE * sizeof(*hits));
    int count = 0;
    if (m && coarse && hits) {
        shapeOfInk(ink, &m->ink);
        count = m->ink.count ? (hand->count < FINE ? hand->count : FINE) : 0;
    }
    if (count) {
        shapeFeatures(&m->ink, m->features);
        for (int i = 0; i < hand->count; i++)
            coarse[i] = (Coarse){i, coarseDistance(m->features, &hand->templates[i], m->ink.count)};
        qsort(coarse, (size_t)hand->count, sizeof(*coarse), compareCoarse);
        for (int i = 0; i < count; i++)
            hits[i] = (KdHandHit){hand->templates[coarse[i].index].cp, fineCost(hand, m, &coarse[i])};
        qsort(hits, (size_t)count, sizeof(*hits), compareHits);
        count = count < KD_HAND_HITS ? count : KD_HAND_HITS;
        memcpy(out, hits, (size_t)count * sizeof(*hits));
    }
    free(m);
    free(coarse);
    free(hits);
    return count;
}
