// SPDX-License-Identifier: AGPL-3.0-or-later
// The + menu, Settings (as KaiPlayer's: 760 wide, a Back pill on the pages), About and the questions.
#include <stdio.h>
#include <string.h>

#include "lang.h"
#include "languages.h"
#include "ui.h"
#include "ui_brand.h"
#include "ui_common.h"
#include "ui_hit.h"

#define PANEL_RADIUS 22
#define MENU_W 520
#define MENU_ROW_H uiPanelPx(54)
#define PANEL_W 760
#define ROW_STEP_H uiPanelPx(50)
#define HEAD_H 84
#define ABOUT_ICON 84
#define BRAND_H 64
#define PICK_ROWS 9
#define TEXT_PX uiPanelPx(17)
#define TEXT_LINE uiPanelPx(25)

static void panelBox(int w, int h, int *x, int *y)
{
    *x = (gfxLayoutWidth() - w) / 2;
    *y = (gfxLayoutHeight() - h) / 2;
    if (*y < FOOTER_H)  // It would cover the help line: too tall for the text size (the preview fails).
        uiNoteCut();
    gfxFillRoundRect(*x, *y, w, h, PANEL_RADIUS, COLOR_SURFACE);
}

static const char *menuLabel(const App *app, MenuItem item)
{
    switch (item) {
        case MENU_SEARCH: return T("Search");
        case MENU_RETRY: return T("Look for the dictionary again");
        case MENU_CLEAR_HISTORY: return T("Clear the history");
        case MENU_CLEAR_FAVORITES: return T("Remove all the favorites");
        case MENU_SORT_FAVORITES: return app->prefs.favorites_by_reading ? T("Order: newest first") : T("Order: by reading");
        case MENU_EXPORT_FAVORITES: return T("Save them for Anki");
        case MENU_EXPORT_DECK: return T("Save them as a deck (.apkg)");
        case MENU_SETTINGS: return T("Settings");
        case MENU_EXIT: return T("Exit KaiJisho");
        case MENU_COUNT: break;
    }
    return "";
}

static void drawMenu(App *app)
{
    MenuItem rows[MENU_COUNT];
    int n = appMenuRows(app, rows), x, y, w = MENU_W, h = 70 + n * MENU_ROW_H + 18;
    panelBox(w, h, &x, &y);
    uiHitAdd(x, y, w, h, HIT_MENU_ITEM, -1);
    int name_w = fontDraw(FONT_BOLD, 22, x + 28, y + 24, "KaiJisho", COLOR_ACCENT);
    fontDraw(FONT_REGULAR, 15, x + 28 + name_w + 12, y + 31, KAIJISHO_VERSION, COLOR_FAINT);
    for (int i = 0; i < n; i++) {
        int ry = y + 70 + i * MENU_ROW_H;
        bool on = i == app->menu_cursor;
        if (on)
            uiRowHighlight(x + 12, ry, w - 24, MENU_ROW_H - 6);
        if (rows[i] == MENU_SETTINGS)  // A thin line before the app's own rows.
            gfxFillRect(x + 28, ry - 4, w - 56, 1, COLOR_SURFACE_HI);
        fontDrawMiddle(on ? FONT_BOLD : FONT_REGULAR, uiPanelPx(21), x + 28, (float)ry + (MENU_ROW_H - 6) / 2.0f, menuLabel(app, rows[i]),
                       COLOR_TEXT);
        uiHitAdd(x + 12, ry, w - 24, MENU_ROW_H - 6, HIT_MENU_ITEM, i);
    }
    uiDrawFooter(T("[A] Choose  [B] Close  [+] Exit"));
}

static void drawTwoChoices(int cursor, const char *title, const char *first, const char *second, HitKind kind)
{
    char lines[3][160];
    const char *answers[2] = {first, second};
    int w = MENU_W + 120, count = uiWrapLines(FONT_BOLD, uiPanelPx(22), title, w - 56, lines, 3), x, y;
    int line = uiPanelPx(32), h = 40 + count * line + 2 * MENU_ROW_H + 30;
    panelBox(w, h, &x, &y);
    uiHitAdd(x, y, w, h, HIT_MENU_ITEM, -1);
    for (int i = 0; i < count; i++)
        fontDraw(FONT_BOLD, uiPanelPx(22), x + 28, y + 22 + i * line, lines[i], COLOR_TEXT);
    for (int i = 0; i < 2; i++) {
        int ry = y + 40 + count * line + i * MENU_ROW_H;
        bool on = i == cursor;
        if (on)
            uiRowHighlight(x + 12, ry, w - 24, MENU_ROW_H - 4);
        fontDrawMiddle(on ? FONT_BOLD : FONT_REGULAR, uiPanelPx(21), x + 28, (float)ry + (MENU_ROW_H - 4) / 2.0f, answers[i], COLOR_TEXT);
        uiHitAdd(x + 12, ry, w - 24, MENU_ROW_H - 4, kind, i);
    }
}

// Paragraphs from y down, the first one brighter; where they end. Only measures without draw.
static int paragraphs(const char *const *texts, size_t count, int x, int y, int w, bool draw)
{
    for (size_t p = 0; p < count; p++) {
        char lines[7][160];
        int n = uiWrapLines(FONT_REGULAR, TEXT_PX, texts[p], w, lines, 7);
        for (int i = 0; i < n; i++, y += TEXT_LINE)
            if (draw)
                fontDraw(FONT_REGULAR, TEXT_PX, x, y, lines[i], p == 0 ? COLOR_TEXT : COLOR_DIM);
        y += 12;
    }
    return y;
}

static int drawSources(int x, int y, int w, bool draw)
{
    const char *texts[] = {
        T("The dictionary's files are made from these sources. They aren't part of the app."),
        T("JMdict, JMnedict, KANJIDIC2 and RADKFILE/KRADFILE are the property of the Electronic Dictionary Research and Development "
          "Group, and are used in conformance with the Group's licence (CC BY-SA 4.0): www.edrdg.org/edrdg/licence.html"),
        T("Strokes: KanjiVG, (c) Ulrich Apel, CC BY-SA 3.0: kanjivg.tagaini.net"),
        T("Example sentences: Tatoeba, CC BY 2.0 FR, by the author given with each: tatoeba.org"),
        T("JLPT levels are estimates (there are no official lists): Jonathan Waller's JLPT Resources, CC BY: tanos.co.uk/jlpt. "
          "Words matched by yomitan-jlpt-vocab (CC BY-SA 4.0); kanji lists as kept by OpenJLPT."),
        T("The converted files are under CC BY-SA 4.0 (its text: creativecommons.org/licenses/by-sa/4.0). Conjugation rules: Yomitan, "
          "(c) Yomitan Authors, GPL 3.0 or later. Character data: Unicode, Inc. (Unicode License V3)."),
        T("Every license: github.com/mizuiroame/kaijisho, docs/legal.md"),
    };
    return paragraphs(texts, sizeof(texts) / sizeof(texts[0]), x, y, w, draw);
}

static int drawCredits(int x, int y, int w, bool draw)
{
    const char *texts[] = {
        T("A Japanese dictionary for Switch 2 homebrew, by Mizuiro. Free software under the GNU AGPL 3.0 or later."),
        T("SQLite (public domain), Zstandard (BSD), stb_image and stb_truetype (public domain or MIT), curl, Jansson (MIT), "
          "zlib, Noto Sans (SIL OFL 1.1) and the console's fonts. Also libnx, libounce and Mesa."),
        T("Not affiliated with any of them, nor with Nintendo."),
    };
    return paragraphs(texts, sizeof(texts) / sizeof(texts[0]), x, y, w, draw);
}

static void drawTextPage(App *app)
{
    bool credits = app->settings_page == SET_CREDITS;
    int w = PANEL_W, x, y, text_w = w - 64, icon = credits ? ABOUT_ICON + 20 : 0;
    int text_h = credits ? drawCredits(0, 0, text_w, false) : drawSources(0, 0, text_w, false);
    int h = HEAD_H + icon + text_h + (credits ? BRAND_H : 0) + 28;
    panelBox(w, h, &x, &y);
    uiHitAdd(x, y, w, h, HIT_ROW, -1);
    int tx = x + 28 + uiDrawPanelBack(x, y);
    fontDrawMiddle(FONT_BOLD, 22, tx, (float)y + 40.0f, T(appSettingsTitle(app)), COLOR_TEXT);
    if (credits) {
        uiDrawAppIcon(x + 32, y + HEAD_H, ABOUT_ICON);
        fontDraw(FONT_BOLD, 30, x + 32 + ABOUT_ICON + 22, y + HEAD_H + 8, "KaiJisho", COLOR_TEXT);
        fontDraw(FONT_REGULAR, 18, x + 32 + ABOUT_ICON + 22, y + HEAD_H + 50, KAIJISHO_VERSION, COLOR_DIM);
        drawCredits(x + 32, y + HEAD_H + icon, text_w, true);
        uiDrawBrandRight(x + w - 32, y + h - 20 - BRAND_H, BRAND_H);
    } else {
        drawSources(x + 32, y + HEAD_H, text_w, true);
    }
    uiDrawFooter(T("[B] Back"));
}

static void drawValue(const PanelRow *r, bool on, int x, int ry, int w, int i)
{
    float mid = (float)ry + (ROW_STEP_H - 4) / 2.0f;
    int right = x + w - 34, most = w / 2 - 20;
    const char *shown = r->value_is_name ? T(r->value) : r->value;
    FontFace face = r->kind == ROW_INFO ? FONT_REGULAR : FONT_BOLD;
    int px = uiPanelPx(r->kind == ROW_STEP ? 20 : 18), vw = fontTextWidth(face, px, shown);
    vw = vw > most ? most : vw;
    if (r->kind == ROW_ACTION) {  // What A does now, in the accent color; no page behind it.
        fontDrawClipped(face, px, right - vw, (int)mid - px * 2 / 3, vw + 1, shown, COLOR_ACCENT);
        uiHitAdd(x + 14, ry, w - 28, ROW_STEP_H - 4, HIT_ROW, i);
        return;
    }
    if (r->kind == ROW_STEP) {
        gfxFillTriangleRight(right - 10, (int)mid - 8, 10, 16, COLOR_DIM);
        fontDrawMiddle(FONT_BOLD, px, right - 22 - vw, mid, shown, COLOR_ACCENT);
        gfxFillTriangleLeft(right - 42 - vw, (int)mid - 8, 10, 16, COLOR_DIM);
        int half = right - 22 - vw / 2 - (x + 14);  // The middle of the value: an arrow at each side.
        uiHitAdd(x + 14, ry, half, ROW_STEP_H - 4, HIT_ROW_STEP, i * 2);
        uiHitAdd(x + 14 + half, ry, w - 28 - half, ROW_STEP_H - 4, HIT_ROW_STEP, i * 2 + 1);
        return;
    }
    int arrow = r->kind == ROW_INFO ? 0 : 22;
    if (shown[0])
        fontDrawClipped(face, px, right - arrow - vw, (int)mid - px * 2 / 3, vw + 1, shown, r->kind == ROW_INFO ? COLOR_DIM : COLOR_TEXT);
    if (arrow)
        gfxFillTriangleRight(right - 10, (int)mid - 8, 10, 16, on ? COLOR_TEXT : COLOR_DIM);
    uiHitAdd(x + 14, ry, w - 28, ROW_STEP_H - 4, HIT_ROW, i);
}

static void drawSettings(App *app)
{
    PanelRow rows[PANEL_ROWS_MAX];
    int n = appSettingsRows(app, rows), x, y, w = PANEL_W;
    bool top = app->settings_page == SET_MAIN;
    int help_px = uiPanelPx(16), help_line = uiPanelPx(22);
    int h = HEAD_H + n * ROW_STEP_H + 26 + 2 * help_line + (top ? 30 : 0);
    panelBox(w, h, &x, &y);
    uiHitAdd(x, y, w, h, HIT_ROW, -1);
    int tx = x + 28 + (top ? 0 : uiDrawPanelBack(x, y));
    fontDrawMiddle(FONT_BOLD, 22, tx, (float)y + 40.0f, T(appSettingsTitle(app)), COLOR_TEXT);
    for (int i = 0; i < n; i++) {
        int ry = y + HEAD_H + i * ROW_STEP_H;
        bool on = i == app->settings_cursor;
        if (on)
            uiRowHighlight(x + 14, ry, w - 28, ROW_STEP_H - 4);
        fontDrawMiddle(on ? FONT_BOLD : FONT_REGULAR, uiPanelPx(21), x + 32, (float)ry + (ROW_STEP_H - 4) / 2.0f, T(rows[i].label), COLOR_TEXT);
        drawValue(&rows[i], on, x, ry, w, i);
    }
    if (app->settings_cursor < n) {
        char lines[2][160];
        int count = uiWrapLines(FONT_REGULAR, help_px, T(rows[app->settings_cursor].help), w - 64, lines, 2);
        for (int i = 0; i < count; i++)
            fontDraw(FONT_REGULAR, help_px, x + 32, y + HEAD_H + n * ROW_STEP_H + 10 + i * help_line, lines[i], COLOR_DIM);
    }
    if (top)
        fontDrawClipped(FONT_REGULAR, 16, x + 32, y + h - 40, w - 64, T("Open source (AGPL 3.0)  \xC2\xB7  by Mizuiro"), COLOR_FAINT);
    if (app->settings_page == SET_DATA && appDataDownloading(NULL, NULL))
        uiDrawFooter(T("[A] Choose  [B] Stop the download"));
    else
        uiDrawFooter(top ? T("[A] Open  [B] Close") : T("[<>] Change  [A] Choose  [B] Back"));
}

static void drawPick(App *app)
{
    int count = languagesCount(), rows = count < PICK_ROWS ? count : PICK_ROWS, x, y, w = 640, row_h = uiPanelPx(50);
    int h = 80 + rows * row_h + 24;
    panelBox(w, h, &x, &y);
    uiHitAdd(x, y, w, h, HIT_PICK, -1);
    fontDraw(FONT_BOLD, 22, x + 28, y + 24, T("Language"), COLOR_TEXT);
    int first = app->pick_cursor >= rows ? app->pick_cursor - rows + 1 : 0;
    for (int r = 0; r < rows && first + r < count; r++) {
        int i = first + r, ry = y + 76 + r * row_h;
        bool on = i == app->pick_cursor;
        if (on)
            uiRowHighlight(x + 12, ry, w - 24, row_h - 4);
        fontDrawClipped(on ? FONT_BOLD : FONT_REGULAR, uiPanelPx(20), x + 28, ry + (row_h - 4) / 2 - uiPanelPx(20) * 2 / 3, w - 56, languageName(i), COLOR_TEXT);
        uiHitAdd(x + 12, ry, w - 24, row_h - 4, HIT_PICK, i);
    }
    uiDrawFooter(T("[A] Choose  [B] Back"));
}

void uiDrawPanel(App *app)
{
    uiDim();
    switch (app->panel) {
        case PANEL_MENU: drawMenu(app); break;
        case PANEL_EXIT:
            drawTwoChoices(app->menu_cursor, T("Exit KaiJisho?"), T("Exit"), T("Cancel"), HIT_EXIT_ITEM);
            uiDrawFooter(T("[A] Choose  [B] Close  [+] Exit"));
            break;
        case PANEL_CONFIRM:
            drawTwoChoices(app->confirm_cursor,
                           app->confirm == CONFIRM_HISTORY ? T("Clear the whole history?") : T("Remove all the favorites?"),
                           app->confirm == CONFIRM_HISTORY ? T("Clear it") : T("Remove them"), T("Cancel"), HIT_CONFIRM_ITEM);
            uiDrawFooter(T("[A] Choose  [B] Close"));
            break;
        case PANEL_SETTINGS:
            if (app->settings_page == SET_SOURCES || app->settings_page == SET_CREDITS)
                drawTextPage(app);
            else
                drawSettings(app);
            break;
        case PANEL_PICK: drawPick(app); break;
        case PANEL_NONE: break;
    }
}
