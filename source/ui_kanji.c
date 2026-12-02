// SPDX-License-Identifier: AGPL-3.0-or-later
// The Kanji tab, and a kanji's page with its strokes drawn one by one.
#include <stdio.h>
#include <string.h>

#include "lang.h"
#include "ui.h"
#include "ui_common.h"
#include "ui_hit.h"

#define DRAW_SIZE 260
#define STROKE_NS 420000000ull      // To draw one,
#define STROKE_GAP_NS 130000000ull  // and before the next.
#define CURVE_STEPS 10
#define STROKE_WIDTH 8.0f
#define FOUND_X 560
#define INK_WIDTH 11.0f

// --- Strokes ---

static KdPoint curvePoint(const KdPoint *p, float t)
{
    float u = 1.0f - t, a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
    return (KdPoint){a * p[0].x + b * p[1].x + c * p[2].x + d * p[3].x, a * p[0].y + b * p[1].y + c * p[2].y + d * p[3].y};
}

// The part of a stroke that's drawn: 0 nothing, 1 all.
static void drawStroke(const KdStroke *s, float part, float x, float y, float scale, Color color)
{
    int steps = s->curve_count * CURVE_STEPS, last = (int)((float)steps * part + 0.5f);
    for (int i = 0; i < last; i++) {
        const KdPoint *c = &s->points[i / CURVE_STEPS * 3];
        KdPoint from = curvePoint(c, (float)(i % CURVE_STEPS) / CURVE_STEPS);
        KdPoint to = curvePoint(c, (float)(i % CURVE_STEPS + 1) / CURVE_STEPS);
        gfxLine(x + from.x * scale, y + from.y * scale, x + to.x * scale, y + to.y * scale, STROKE_WIDTH, color);
    }
}

// A square of manuscript paper, with its cross.
static void drawPaper(int x, int y, int size)
{
    gfxFillRoundRect(x, y, size, size, 12, COLOR_PAPER);
    for (int i = 0; i < 4; i++) {
        bool vertical = i % 2, second = i >= 2;
        int at = second ? size - 13 : 12;
        gfxFillRect(vertical ? x + at : x + 12, vertical ? y + 12 : y + at, vertical ? 1 : size - 24,
                    vertical ? size - 24 : 1, COLOR_PAPER_LINE);
    }
    for (int i = 16; i < size - 20; i += 12) {
        gfxFillRect(x + i, y + size / 2, 6, 1, COLOR_PAPER_LINE);
        gfxFillRect(x + size / 2, y + i, 1, 6, COLOR_PAPER_LINE);
    }
}

static void drawDrawing(App *app, int x, int y, uint64_t now_ns)
{
    const KdDrawing *d = &app->kanji->drawing;
    drawPaper(x, y, DRAW_SIZE);
    uiHitAdd(x, y, DRAW_SIZE, DRAW_SIZE, HIT_STROKES, 0);
    float scale = (float)DRAW_SIZE / KD_DRAWING_SIZE;
    uint64_t since = now_ns > app->strokes_start_ns ? now_ns - app->strokes_start_ns : 0;
    for (int i = 0; i < d->count; i++)
        drawStroke(&d->strokes[i], 1.0f, (float)x, (float)y, scale, gfxMix(COLOR_PAPER, COLOR_PAPER_LINE, 120));
    for (int i = 0; i < d->count; i++) {
        uint64_t start = (uint64_t)i * (STROKE_NS + STROKE_GAP_NS);
        if (since <= start)
            break;
        float part = (float)(since - start) / (float)STROKE_NS;
        drawStroke(&d->strokes[i], part > 1.0f ? 1.0f : part, (float)x, (float)y, scale,
                   part > 1.0f ? COLOR_INK : GFX_RGB(0xC8, 0x3C, 0x22));
    }
    if (d->count == 0) {  // KanjiVG doesn't have it: the font's.
        char text[8];
        text[kdEncode(app->kanji->kanji.cp, text)] = 0;
        fontDrawCentered(FONT_REGULAR, 180, (float)x + DRAW_SIZE / 2.0f, (float)y + DRAW_SIZE / 2.0f, text, COLOR_INK);
    }
}

// --- A kanji's page ---

static void joinTexts(const KdTexts *texts, const char *between, char *out, size_t size)
{
    size_t used = 0;
    out[0] = 0;
    for (int i = 0; i < texts->count && used + 1 < size; i++) {
        used += kdCopy(out + used, size - used, i ? between : "", i ? strlen(between) : 0);
        used += kdCopy(out + used, size - used, texts->items[i], strlen(texts->items[i]));
    }
}

static void drawLine(Flow *f, const char *label, const char *text, int px, Color color)
{
    if (!text[0])
        return;
    int column = uiPx(120), left = f->left;
    uiFlowText(f, FONT_REGULAR, uiPx(16), label, COLOR_FAINT);
    f->x = f->left + column;
    f->left += column;
    uiFlowText(f, FONT_REGULAR, px, text, color);
    f->left = left;
    uiFlowNewLine(f);
}

static void drawFacts(const KdKanji *k, bool jlpt, Flow *f)
{
    char text[64];
    snprintf(text, sizeof(text), T("%d strokes"), k->strokes);
    uiFlowTag(f, text, COLOR_SURFACE_HI, COLOR_TEXT);
    if (k->grade >= 1 && k->grade <= 6)
        snprintf(text, sizeof(text), T("school grade %d"), k->grade);
    else if (k->grade == 8)
        snprintf(text, sizeof(text), "%s", T("secondary school"));
    else if (k->grade >= 9)
        snprintf(text, sizeof(text), "%s", T("used in names"));
    else
        text[0] = 0;
    if (text[0])
        uiFlowTag(f, text, COLOR_SURFACE_HI, COLOR_TEXT);
    if (k->frequency) {
        snprintf(text, sizeof(text), T("number %d in newspapers"), k->frequency);
        uiFlowTag(f, text, COLOR_SURFACE_HI, COLOR_TEXT);
    }
    if (k->jlpt && jlpt) {
        snprintf(text, sizeof(text), T("JLPT N%d (estimate)"), k->jlpt);
        uiFlowTag(f, text, COLOR_SURFACE_HI, COLOR_COMMON);
    }
    uiFlowNewLine(f);
}

// What is said of the kanji, at the right of its drawing; where it ends. Only measures without draw.
static int drawAboutKanji(const App *app, bool draw)
{
    const KdKanjiPage *page = app->kanji;
    char text[500];
    int x = MARGIN + DRAW_SIZE + 30, hidden = 1 << 29;  // A flow from hidden to hidden draws nothing.
    Flow f = uiFlow(x, PAGE_TOP + 4, gfxLayoutWidth() - MARGIN - x, uiPx(33), draw ? PAGE_TOP : hidden,
                    draw ? appKanjiWordsTop(app) - 8 : hidden);
    joinTexts(&page->kanji.meanings, ", ", text, sizeof(text));
    uiFlowText(&f, FONT_BOLD, uiPx(25), text, COLOR_TEXT);
    uiFlowNewLine(&f);
    drawFacts(&page->kanji, app->prefs.show_jlpt, &f);
    joinTexts(&page->kanji.on, "\xE3\x80\x81", text, sizeof(text));
    drawLine(&f, T("On'yomi"), text, uiPx(22), COLOR_ACCENT);
    joinTexts(&page->kanji.kun, "\xE3\x80\x81", text, sizeof(text));
    drawLine(&f, T("Kun'yomi"), text, uiPx(22), COLOR_ACCENT);
    joinTexts(&page->kanji.names, "\xE3\x80\x81", text, sizeof(text));
    drawLine(&f, T("In names"), text, uiPx(18), COLOR_DIM);
    drawLine(&f, T("Components"), page->kanji.parts, uiPx(20), COLOR_DIM);
    return f.y;
}

static void drawKanjiWords(App *app)
{
    int top = appKanjiWordsTop(app), bottom = appListBottom(), x = MARGIN - 12, w = gfxLayoutWidth() - 2 * x;
    int row_h = appRowH(app);
    const Place *place = &app->nav[app->nav_count - 1];
    uiHitAdd(0, top, gfxLayoutWidth(), bottom - top, HIT_LIST, 0);
    uiHitClip(top, bottom);
    for (int i = place->scroll / row_h; i < app->kanji->word_count; i++) {
        int y = top + i * row_h - place->scroll;
        if (y >= bottom)
            break;
        const KdRow *row = &app->kanji->words[i];
        ListWord word = {.entry = row->hit.entry, .head = row->head, .reading = row->reading, .gloss = row->gloss,
                         .jlpt = app->prefs.show_jlpt ? row->jlpt : 0};
        uiDrawWordRow(x, y, w, &word, i == place->link && app->panel == PANEL_NONE, appIsFavorite(app, word.entry), ROW_PLAIN,
                      NULL, i);
    }
    uiHitClip(-100000, 100000);
    uiDrawScrollBar(gfxLayoutWidth() - 12, top, bottom, place->scroll, app->kanji->word_count * row_h);
}

void uiDrawKanjiPage(App *app, uint64_t now_ns)
{
    if (app->opened && app->status[KD_PACKAGE_CORE] != KD_DB_OK) {
        uiDrawNoData(app, false);
    } else if (app->kanji && app->kanji->found) {
        // The words begin under the drawing, or under the text when the text size makes it longer, keeping two rows.
        int most = appListBottom() - 2 * appRowH(app), end = drawAboutKanji(app, false) + 8;
        app->kanji_words_top = end < most ? end : most;
        drawKanjiWords(app);
        gfxFillRect(0, 0, gfxLayoutWidth(), appKanjiWordsTop(app), COLOR_BG);
        gfxFillRect(0, appListBottom(), gfxLayoutWidth(), FOOTER_H, COLOR_BG);
        drawDrawing(app, MARGIN, PAGE_TOP, now_ns);
        drawAboutKanji(app, true);
    } else if (app->kanji) {
        fontDrawCentered(FONT_BOLD, 26, (float)gfxLayoutWidth() / 2.0f, 320.0f, T("This kanji isn't in the dictionary."),
                         COLOR_TEXT);
    } else {
        uiDrawSpinner((float)gfxLayoutWidth() / 2.0f, 340.0f, 22.0f, now_ns, COLOR_ACCENT);
    }
    uiDrawPageBar(app);
    int w = uiPillWidth("Y", T("Search"));
    uiDrawPill(MARGIN + 150, 14, w, 38, "Y", T("Search"), false, HIT_SEARCH, 0);
    uiDrawFooter(T("[^v] Word  [RS] Scroll  [A] Open  [X] Strokes again  [Y] Search  [B] Back  [+] Menu"));
}

// --- The tab ---

static void drawComponents(App *app)
{
    const KdComponents *c = &app->index->components;
    int top = GRID_TOP, bottom = appListBottom(), pitch = GRID_CELL;
    uiHitAdd(0, top, FOUND_X - 20, bottom - top, HIT_GRID, PANE_COMPONENTS);
    uiHitClip(top, bottom);
    for (int i = 0; i < c->count; i++) {
        int x = MARGIN + i % GRID_COLUMNS * pitch, y = top + i / GRID_COLUMNS * pitch - app->grid.scroll;
        if (y + pitch <= top || y >= bottom)
            continue;
        bool on = i == app->grid.cursor && app->pane == PANE_COMPONENTS && app->panel == PANEL_NONE;
        bool chosen = app->chosen[i], possible = app->possible[i];
        gfxFillRoundRect(x, y, pitch - 4, pitch - 4, 9, chosen ? COLOR_ACCENT : COLOR_SURFACE);
        if (on)
            gfxFillRoundRect(x + 6, y + pitch - 10, pitch - 16, 3, 1, chosen ? COLOR_TEXT : COLOR_ACCENT);
        const char *shape = fontCanDraw(FONT_REGULAR, c->items[i].shape) ? c->items[i].shape : c->items[i].part;
        fontDrawCentered(FONT_REGULAR, 27, (float)x + (float)pitch / 2.0f - 2.0f, (float)y + (float)pitch / 2.0f - 4.0f, shape,
                         chosen ? COLOR_BG : possible ? COLOR_TEXT : COLOR_FAINT);
        uiHitAdd(x, y, pitch - 4, pitch - 4, HIT_COMPONENT, i);
    }
    uiHitClip(-100000, 100000);
    uiDrawScrollBar(FOUND_X - 18, top, bottom, app->grid.scroll, (c->count + GRID_COLUMNS - 1) / GRID_COLUMNS * pitch);
}

static void drawFound(App *app)
{
    int top = GRID_TOP, bottom = appListBottom(), pitch = FOUND_CELL;
    uiHitAdd(FOUND_X - 20, top, gfxLayoutWidth() - FOUND_X + 20, bottom - top, HIT_GRID, PANE_FOUND);
    uiHitClip(top, bottom);
    for (int i = 0; i < app->found_count; i++) {
        int x = FOUND_X + i % FOUND_COLUMNS * (pitch + 10), y = top + i / FOUND_COLUMNS * pitch - app->found_list.scroll;
        if (y + pitch <= top || y >= bottom)
            continue;
        bool on = i == app->found_list.cursor && app->pane == PANE_FOUND && app->panel == PANEL_NONE;
        char text[8], strokes[12];
        text[kdEncode(app->found[i], text)] = 0;
        if (on)
            gfxFillRoundRect(x, y, pitch + 8, pitch - 4, 10, COLOR_SURFACE_HI);
        fontDrawCentered(FONT_REGULAR, 42, (float)x + (float)pitch / 2.0f, (float)y + (float)pitch / 2.0f - 2.0f, text, COLOR_TEXT);
        const KdKanjiInfo *info = kdKanjiInfo(app->index->kanji, app->index->kanji_count, app->found[i]);
        if (info) {
            snprintf(strokes, sizeof(strokes), "%d", info->strokes);
            fontDraw(FONT_REGULAR, 13, x + pitch - 10, y + 6, strokes, COLOR_FAINT);
        }
        uiHitAdd(x, y, pitch + 8, pitch - 4, HIT_FOUND, i);
    }
    uiHitClip(-100000, 100000);
    uiDrawScrollBar(gfxLayoutWidth() - 12, top, bottom, app->found_list.scroll,
                    (app->found_count + FOUND_COLUMNS - 1) / FOUND_COLUMNS * pitch);
}

static int drawPillLeft(int right, const char *key, const char *label, HitKind kind)
{
    int w = uiPillWidth(key, label);
    uiDrawPill(right - w, 76, w, 40, key, label, false, kind, 0);
    return right - w - 10;
}

static void drawKanjiBar(App *app)
{
    char text[128];
    int right = gfxLayoutWidth() - MARGIN;
    if (app->drawing)
        snprintf(text, sizeof(text), "%s", T("Write a kanji or a kana"));
    else if (app->reading[0])
        snprintf(text, sizeof(text), T("Read %s: %d"), app->reading, app->found_count);
    else if (app->chosen_count)
        snprintf(text, sizeof(text), T("With these components: %d"), app->found_count);
    else
        snprintf(text, sizeof(text), "%s", T("Choose the components of a kanji"));
    fontDrawMiddle(FONT_BOLD, 21, MARGIN, 96.0f, text, COLOR_TEXT);
    right = drawPillLeft(right, "-", app->drawing ? T("Components") : T("Write"), HIT_DRAW);
    if (app->drawing) {
        right = drawPillLeft(right, "Y", T("Clear"), HIT_DRAW_CLEAR);
        drawPillLeft(right, app->pane == PANE_FOUND ? NULL : "X", T("Undo"), HIT_DRAW_UNDO);
        return;
    }
    right = drawPillLeft(right, "Y", T("By reading"), HIT_KANJI_TYPE);
    if (app->chosen_count || app->reading[0])
        drawPillLeft(right, "X", T("Clear"), HIT_KANJI_CLEAR);
}

static void drawInk(const App *app)
{
    for (int s = 0; s < app->ink.count; s++) {
        const KdInkStroke *stroke = &app->ink.strokes[s];
        const KdPoint *p = stroke->points;
        for (int i = 0; i < stroke->count; i++) {  // A stroke of one point is a dot.
            const KdPoint *from = &p[i ? i - 1 : 0];
            gfxLine(PAPER_X + from->x, PAPER_Y + from->y, PAPER_X + p[i].x, PAPER_Y + p[i].y, INK_WIDTH, COLOR_INK);
        }
    }
}

static void drawWriting(App *app, uint64_t now_ns)
{
    drawPaper(PAPER_X, PAPER_Y, PAPER_SIZE);
    drawInk(app);
    if (app->pane == PANE_COMPONENTS && !app->touch_drawing && app->panel == PANEL_NONE) {  // The stick's pen.
        float x = PAPER_X + app->pen_x, y = PAPER_Y + app->pen_y, r = app->pen_down ? 8.0f : 12.0f;
        gfxArc(x, y, r, 3.0f, 0.0f, 6.2832f, COLOR_ACCENT);
    }
    if (app->found_count)
        drawFound(app);
    else if (app->hand_waiting)
        uiDrawSpinner(900.0f, 360.0f, 22.0f, now_ns, COLOR_ACCENT);
    else
        fontDrawCentered(FONT_REGULAR, 19, 900.0f, 360.0f, T("With a finger, or with the left stick while holding A"), COLOR_DIM);
}

static const char *kanjiHelp(const App *app)
{
    if (app->drawing && app->pane == PANE_FOUND)
        return T("[A] Open  [X] Words with it  [L] Paper  [Y] Clear  [-] Components  [ZL][ZR] Tabs");
    if (app->drawing)
        return T("[A] Hold to draw  [X] Undo  [Y] Clear  [R] Kanji found  [-] Components  [ZL][ZR] Tabs");
    if (app->pane == PANE_FOUND)
        return T("[A] Open  [L] Components  [X] Clear  [Y] By reading  [-] Write  [ZL][ZR] Tabs  [+] Menu");
    return T("[A] Choose  [R] Kanji found  [X] Clear  [Y] By reading  [-] Write  [ZL][ZR] Tabs  [+] Menu");
}

void uiDrawKanjiTab(App *app, uint64_t now_ns)
{
    bool ready = app->index && app->index->components.count;
    if (ready) {
        if (app->drawing) {
            drawWriting(app, now_ns);
        } else {
            drawComponents(app);
            if (app->found_count)
                drawFound(app);
        }
        gfxFillRect(0, HEADER_H, gfxLayoutWidth(), GRID_TOP - HEADER_H, COLOR_BG);
        gfxFillRect(0, appListBottom(), gfxLayoutWidth(), FOOTER_H, COLOR_BG);
        drawKanjiBar(app);
    } else if (app->opened && app->status[KD_PACKAGE_CORE] != KD_DB_OK) {
        uiDrawNoData(app, true);
    } else if (app->index) {
        fontDrawCentered(FONT_BOLD, 26, (float)gfxLayoutWidth() / 2.0f, 320.0f, T("The dictionary can't be opened."), COLOR_TEXT);
    } else {
        uiDrawSpinner((float)gfxLayoutWidth() / 2.0f, 340.0f, 22.0f, now_ns, COLOR_ACCENT);
    }
    bool no_data = !ready && app->opened && app->status[KD_PACKAGE_CORE] != KD_DB_OK && !app->drawing;
    uiDrawFooter(no_data ? uiNoDataHelp() : kanjiHelp(app));
}
