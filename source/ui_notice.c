#include "ui_notice.h"

#include <stdio.h>
#include <string.h>

#include "font.h"
#include "gfx.h"
#include "ui_common.h"
#include "ui_hit.h"

#define NOTICE_W_MAX (gfxLayoutWidth() - 40 < 760 ? gfxLayoutWidth() - 40 : 760)  // Narrower on a turned screen.
#define NOTICE_W_MIN 300
#define NOTICE_PAD 18
#define NOTICE_ICON 30
#define NOTICE_GAP 14
#define NOTICE_TEXT_PX 20
#define NOTICE_LINE_H 28
#define NOTICE_TOP (HEADER_H + 10)  // Under the header, as a phone's notification under its status bar.
#define NOTICE_RADIUS 22
#define NOTICE_DONE_COLOR GFX_RGB(0x5C, 0xD6, 0x8A)
#define NOTICE_SHADOW_COLOR GFX_RGB(0x06, 0x06, 0x08)
#define NOTICE_EDGE_COLOR GFX_RGB(0x3A, 0x3A, 0x44)

#define NOTICE_LINES 3  // A longer text is cut at the end of the last (the preview fails on it).

// The lines of a bubble's text: broken at spaces, or anywhere in a text without them (Chinese, Japanese).
static int wrap(const char *text, int max_w, char lines[NOTICE_LINES][160])
{
    return uiWrapLines(FONT_REGULAR, NOTICE_TEXT_PX, text, max_w, lines, NOTICE_LINES);
}

static void drawIcon(NoticeKind kind, int cx, int cy)
{
    Color color = kind == NOTICE_ERROR ? COLOR_ERROR : kind == NOTICE_DONE ? NOTICE_DONE_COLOR : COLOR_ACCENT;
    gfxFillCircle(cx, cy, NOTICE_ICON / 2, color);
    if (kind == NOTICE_DONE) {  // A tick.
        gfxLine((float)cx - 7, (float)cy + 1, (float)cx - 2, (float)cy + 6, 3.5f, COLOR_BG);
        gfxLine((float)cx - 2, (float)cy + 6, (float)cx + 8, (float)cy - 5, 3.5f, COLOR_BG);
    } else {
        fontDrawCentered(FONT_BOLD, 22, (float)cx, (float)cy, kind == NOTICE_ERROR ? "!" : "i", COLOR_BG);
    }
}

#define NOTICE_ROW_GAP 10               // Between stacked bubbles.
#define NOTICE_ONE_LINE_H (NOTICE_ICON + 2 * 12)

// A bubble's size for its text, and its lines.
static void measure(const Notice *n, int *w, int *h, int *count, char lines[NOTICE_LINES][160])
{
    int text_max = NOTICE_W_MAX - 2 * NOTICE_PAD - NOTICE_ICON - NOTICE_GAP, text_w = 0;
    *count = wrap(n->text, text_max, lines);
    for (int i = 0; i < *count; i++) {
        int line_w = fontTextWidth(FONT_REGULAR, NOTICE_TEXT_PX, lines[i]);
        text_w = line_w > text_w ? line_w : text_w;
    }
    text_w = text_w > text_max ? text_max : text_w;
    *w = 2 * NOTICE_PAD + NOTICE_ICON + NOTICE_GAP + text_w;
    *w = *w < NOTICE_W_MIN ? NOTICE_W_MIN : *w;
    *h = 2 * NOTICE_PAD - 8 + (*count > 1 ? *count : 1) * NOTICE_LINE_H;
    *h = *h < NOTICE_ONE_LINE_H ? NOTICE_ONE_LINE_H : *h;
}

static float ease(float slide)
{
    float t = 1.0f - slide;  // Quick at first, settling in place (and the same backwards going out).
    return 1.0f - t * t * t;
}

static void drawBubble(const NoticeView *v, int y_place, int w, int h, int count, char lines[NOTICE_LINES][160])
{
    const Notice *n = v->notice;
    float eased = ease(v->slide < 0.0f ? 0.0f : v->slide > 1.0f ? 1.0f : v->slide);
    int x = (gfxLayoutWidth() - w) / 2, y = y_place;
    if (v->leaving)
        x += (int)((1.0f - eased) * (float)(gfxLayoutWidth() - x));  // Out to the side, past the others.
    else
        y = (int)((float)y_place - (1.0f - eased) * (float)(y_place + h + 12));  // In from above.
    int text_max = NOTICE_W_MAX - 2 * NOTICE_PAD - NOTICE_ICON - NOTICE_GAP;
    gfxFillRoundRect(x + 2, y + 6, w, h, NOTICE_RADIUS, NOTICE_SHADOW_COLOR);
    gfxFillRoundRect(x - 1, y - 1, w + 2, h + 2, NOTICE_RADIUS + 1, NOTICE_EDGE_COLOR);
    gfxFillRoundRect(x, y, w, h, NOTICE_RADIUS, COLOR_SURFACE_HI);
    drawIcon(n->kind, x + NOTICE_PAD + NOTICE_ICON / 2, y + h / 2);
    int text_x = x + NOTICE_PAD + NOTICE_ICON + NOTICE_GAP;
    float middle = (float)y + (float)h / 2.0f;
    gfxSetClip(text_x, y, text_max, h);  // A line too long for the bubble is cut at its edge.
    for (int i = 0; i < count; i++) {
        float line_y = middle + ((float)i - (float)(count - 1) / 2.0f) * NOTICE_LINE_H;
        fontDrawMiddle(FONT_REGULAR, NOTICE_TEXT_PX, text_x, line_y, lines[i], COLOR_TEXT);
    }
    gfxResetClip();
    if (v->slide >= 1.0f && !v->leaving)  // Fully in: a tap sends it away.
        uiHitAdd(x, y, w, h, HIT_NOTICE, (int)n->id);
}

void uiDrawNotices(const NoticeView *views, int count)
{
    int heights[NOTICE_STACK + 1];
    for (int i = 0; i < count; i++) {
        int w, line_count;
        char lines[NOTICE_LINES][160];
        measure(views[i].notice, &w, &heights[i], &line_count, lines);
    }
    // Oldest first, so the newer ones are drawn over them while they move.
    for (int i = count - 1; i >= 0; i--) {
        const NoticeView *v = &views[i];
        int w, h, line_count;
        char lines[NOTICE_LINES][160];
        measure(v->notice, &w, &h, &line_count, lines);
        // A row is a one-line bubble and its gap; two-line bubbles above push it further down.
        float y = (float)NOTICE_TOP + v->row * (float)(NOTICE_ONE_LINE_H + NOTICE_ROW_GAP);
        for (int j = 0; j < count; j++)
            if (j != i && views[j].row < v->row - 0.01f && !views[j].leaving)
                y += (float)(heights[j] - NOTICE_ONE_LINE_H) * (v->row - views[j].row < 1.0f ? v->row - views[j].row : 1.0f);
        drawBubble(v, (int)y, w, h, line_count, lines);
    }
}
