// SPDX-License-Identifier: AGPL-3.0-or-later
#include <math.h>
#include <string.h>

#include "kd_text.h"
#include "lang.h"
#include "ui.h"
#include "ui_buttons.h"
#include "ui_common.h"
#include "ui_hit.h"

#define PIECE_SIZE 256
#define TAG_PX 16
#define TAG_PAD 9
#define TAG_H 25
#define GAP 7
#define LINK_PAD 11
#define PILL_PX 18
#define PILL_PAD 18
#define STAR_POINTS 5

Flow uiFlow(int x, int y, int w, int line_h, int top, int bottom)
{
    return (Flow){.x = x, .y = y, .left = x, .right = x + w, .line_h = line_h, .top = top, .bottom = bottom};
}

void uiFlowNewLine(Flow *f)
{
    f->x = f->left;
    f->y += f->line_h;
}

static bool visible(const Flow *f)
{
    return f->y + f->line_h > f->top && f->y < f->bottom;
}

// The bytes of text up to where a line may end: a word and its spaces, or one Japanese letter.
static size_t unitSize(const char *text)
{
    size_t size = strlen(text), at = 0;
    while (at < size) {
        uint32_t cp;
        int bytes = kdDecode(text + at, size - at, &cp);
        bool wide = cp >= 0x2E80 && cp < 0xFFF0;
        if (wide && at > 0)
            return at;
        at += (size_t)bytes;
        if (wide) {  // With the closing mark that follows, which can't begin a line.
            uint32_t next;
            int more = kdDecode(text + at, size - at, &next);
            if (next == 0x3001 || next == 0x3002 || next == 0x300D || next == 0x30FC || next == 0xFF09)
                at += (size_t)more;
            return at;
        }
        if (cp == ' ')
            return at;
    }
    return size;
}

void uiFlowText(Flow *f, FontFace face, int px, const char *text, Color color)
{
    char line[PIECE_SIZE] = "";
    size_t used = 0;
    int start = f->x, width = 0;
    float shift = (float)f->line_h / 2.0f;
    while (*text) {
        size_t unit = unitSize(text);
        unit = unit < PIECE_SIZE - 1 ? unit : PIECE_SIZE - 1;
        char next[PIECE_SIZE * 2];
        memcpy(next, line, used);
        memcpy(next + used, text, unit);
        next[used + unit] = 0;
        int wider = fontTextWidth(face, px, next);
        bool fits = start + wider <= f->right || (used == 0 && start == f->left);
        if (used + unit < PIECE_SIZE && fits) {
            memcpy(line, next, used + unit + 1);
            used += unit;
            width = wider;
            text += unit;
            continue;
        }
        if (visible(f) && used)
            fontDrawMiddle(face, px, start, (float)f->y + shift, line, color);
        uiFlowNewLine(f);
        start = f->x;
        used = 0;
        width = 0;
        line[0] = 0;
    }
    if (visible(f) && used)
        fontDrawMiddle(face, px, start, (float)f->y + shift, line, color);
    f->x = start + width;
}

// Room for a box of width w on this line, or the next one.
static void makeRoom(Flow *f, int w)
{
    if (f->x > f->left && f->x + w > f->right)
        uiFlowNewLine(f);
}

void uiFlowTag(Flow *f, const char *text, Color back, Color front)
{
    int px = uiPx(TAG_PX), pad = uiPx(TAG_PAD), h = uiPx(TAG_H), w = fontTextWidth(FONT_REGULAR, px, text) + 2 * pad;
    makeRoom(f, w);
    if (visible(f)) {
        gfxFillRoundRect(f->x, f->y + (f->line_h - h) / 2, w, h, 7, back);
        fontDrawMiddle(FONT_REGULAR, px, f->x + pad, (float)f->y + (float)f->line_h / 2.0f, text, front);
    }
    f->x += w + GAP;
}

void uiFlowLink(Flow *f, int px, const char *text, bool on, int link)
{
    int w = fontTextWidth(FONT_REGULAR, px, text) + 2 * LINK_PAD, h = f->line_h - 6;
    makeRoom(f, w);
    if (visible(f)) {
        int y = f->y + 3;
        gfxFillRoundRect(f->x, y, w, h, 9, on ? COLOR_ACCENT : COLOR_SURFACE_HI);
        fontDrawMiddle(FONT_REGULAR, px, f->x + LINK_PAD, (float)f->y + (float)f->line_h / 2.0f, text,
                       on ? COLOR_BG : COLOR_TEXT);
        uiHitAdd(f->x, y, w, h, HIT_LINK, link);
    }
    f->x += w + GAP;
}

int uiDrawJlpt(int right, float cy, int level)
{
    if (level < 1 || level > 5)
        return 0;
    char text[4] = {'N', (char)('0' + level), 0};
    return uiDrawBadge(right, cy, text);
}

int uiDrawBadge(int right, float cy, const char *text)
{
    int px = uiPx(14), h = uiPx(22), w = fontTextWidth(FONT_BOLD, px, text) + px;
    gfxFillRoundRect(right - w, (int)cy - h / 2, w, h, 7, COLOR_SURFACE_HI);
    fontDrawMiddle(FONT_BOLD, px, right - w + px / 2, cy, text, COLOR_COMMON);
    return w;
}

static void starPoint(float cx, float cy, float radius, int i, float *x, float *y)
{
    float r = i % 2 ? radius * 0.42f : radius;
    float a = (float)i * (float)M_PI / STAR_POINTS - (float)M_PI / 2.0f;
    *x = cx + cosf(a) * r;
    *y = cy + sinf(a) * r;
}

void uiDrawStar(float cx, float cy, float radius, bool full, Color color)
{
    for (int i = 0; i < 2 * STAR_POINTS; i++) {
        float x0, y0, x1, y1;
        starPoint(cx, cy, radius, i, &x0, &y0);
        starPoint(cx, cy, radius, i + 1, &x1, &y1);
        if (full)
            gfxTriangle(cx, cy, x0, y0, x1, y1, color);
        else
            gfxLine(x0, y0, x1, y1, 2.0f, color);
    }
}

int uiPillWidth(const char *key, const char *label)
{
    return fontTextWidth(FONT_BOLD, PILL_PX, label) + 2 * PILL_PAD + (key ? uiButtonWidth(key) + 9 : 0);
}

void uiDrawPill(int x, int y, int w, int h, const char *key, const char *label, bool on, HitKind kind, int arg)
{
    gfxFillRoundRect(x, y, w, h, h / 2, on ? COLOR_ACCENT : COLOR_SURFACE_HI);
    int tx = x + PILL_PAD;
    if (key) {
        uiDrawButton(tx, (float)y + (float)h / 2.0f, key, on ? COLOR_BG : COLOR_SURFACE, COLOR_TEXT);
        tx += uiButtonWidth(key) + 9;
    }
    gfxSetClip(tx, y, x + w - tx - 6, h);
    fontDrawMiddle(FONT_BOLD, PILL_PX, tx, (float)y + (float)h / 2.0f, label, on ? COLOR_BG : COLOR_TEXT);
    gfxResetClip();
    uiHitAdd(x, y, w, h, kind, arg);
}

void uiDrawPageBar(App *app)
{
    int w = uiPillWidth(NULL, T("Back")) + 16;
    gfxFillRoundRect(MARGIN, 14, w, 38, 19, COLOR_SURFACE_HI);
    gfxFillTriangleLeft(MARGIN + 16, 26, 10, 14, COLOR_TEXT);
    fontDrawMiddle(FONT_BOLD, PILL_PX, MARGIN + 34, 33.0f, T("Back"), COLOR_TEXT);
    uiHitAdd(MARGIN - 8, 6, w + 16, 54, HIT_BACK, 0);
    uiDrawStatus(&app->sys, app->prefs.clock_24h, gfxLayoutWidth() - MARGIN, 18, COLOR_TEXT, COLOR_DIM);
}

void uiDrawScrollBar(int x, int top, int bottom, int scroll, int content)
{
    int visible_h = bottom - top;
    if (content <= visible_h)
        return;
    int bar = visible_h * visible_h / content;
    bar = bar < 24 ? 24 : bar;
    int at = top + (visible_h - bar) * scroll / (content - visible_h);
    gfxFillRoundRect(x, at, 4, bar, 2, COLOR_FAINT);
}
