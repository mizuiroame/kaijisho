// SPDX-License-Identifier: AGPL-3.0-or-later
// The Search tab and the lists of words.
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "kd_deinflect.h"
#include "lang.h"
#include "tagnames.h"
#include "ui.h"
#include "ui_buttons.h"
#include "ui_common.h"
#include "ui_hit.h"

#define HEAD_PX 30
#define READING_PX 20
#define GLOSS_PX 19
#define BOX_Y 76
#define BOX_H 52
#define STAR_W 40
#define RELEASES "github.com/mizuiroame/kaijisho/releases"

// "past ← negative": the conjugations, from the word's form to the one typed.
static void chainText(const KdHit *hit, char *out, size_t size)
{
    size_t used = 0;
    out[0] = 0;
    for (int i = 0; i < hit->trace_count && used + 1 < size; i++) {
        const char *name = kdTransformName(hit->trace[i]);
        int n = snprintf(out + used, size - used, "%s%s", i ? " \xE2\x86\x92 " : "", name ? transformName(name) : "");
        used += n > 0 ? (size_t)n : 0;
    }
}

void uiDrawWordRow(int x, int y, int w, const ListWord *word, bool on, bool favorite, WordRow kind, const char *right,
                   int index)
{
    int h = uiPx(ROW_H) - 4, tx = x + 18, end = x + w - 18, small = uiPx(16);
    if (on)
        uiRowHighlight(x, y, w, h);
    uiHitAdd(x, y, w, h, HIT_ROW_WORD, index);
    float mid = (float)y + (float)h / 2.0f;
    if (kind == ROW_HISTORY) {
        gfxLine((float)end - 18.0f, mid - 6.0f, (float)end - 6.0f, mid + 6.0f, 2.5f, COLOR_FAINT);
        gfxLine((float)end - 18.0f, mid + 6.0f, (float)end - 6.0f, mid - 6.0f, 2.5f, COLOR_FAINT);
        uiHitAdd(end - STAR_W + 8, y, STAR_W, h, HIT_ROW_REMOVE, index);
        end -= STAR_W;
    }
    if (kind != ROW_PLAIN || favorite) {
        uiDrawStar((float)end - 12.0f, mid, (float)uiPx(11), favorite, favorite ? COLOR_ACCENT : COLOR_FAINT);
        if (kind != ROW_PLAIN)
            uiHitAdd(end - STAR_W + 8, y, STAR_W, h, HIT_ROW_STAR, index);
        end -= STAR_W;
    }
    int level = appIsName(word) ? uiDrawBadge(end, mid, T("Name")) : uiDrawJlpt(end, mid, word->jlpt);
    end -= level ? level + 14 : 0;
    if (right && right[0]) {
        end -= fontTextWidth(FONT_REGULAR, small, right);
        fontDrawMiddle(FONT_REGULAR, small, end, (float)(y + uiPx(22)), right, COLOR_FAINT);
        end -= 16;
    }
    gfxSetClip(tx, y, end - tx, h);
    tx += fontDrawMiddle(FONT_BOLD, uiPx(HEAD_PX), tx, (float)(y + uiPx(23)), word->head, COLOR_TEXT) + 14;
    tx += fontDrawMiddle(FONT_REGULAR, uiPx(READING_PX), tx, (float)(y + uiPx(24)), word->reading, COLOR_ACCENT) + 14;
    if (word->hit && word->hit->match == KD_MATCH_INFLECTED) {
        char chain[256];
        chainText(word->hit, chain, sizeof(chain));
        fontDrawMiddle(FONT_REGULAR, small, tx, (float)(y + uiPx(24)), chain, COLOR_DIM);
    }
    gfxResetClip();
    fontDrawClipped(FONT_REGULAR, uiPx(GLOSS_PX), x + 18, y + uiPx(41), end - x - 18, word->gloss, COLOR_DIM);
}

static void drawRows(App *app, HomeTab tab)
{
    int top = appListTop(tab), bottom = appListBottom(), x = MARGIN - 12, w = gfxLayoutWidth() - 2 * x;
    const List *list = appList(app, tab);
    int row = appRowH(app);
    uiHitAdd(0, top, gfxLayoutWidth(), bottom - top, HIT_LIST, 0);
    uiHitClip(top, bottom);
    for (int i = list->scroll / row; i < appListCount(app, tab); i++) {
        int y = top + i * row - list->scroll;
        if (y >= bottom)
            break;
        ListWord word;
        char when[32] = "";
        if (!appListWord(app, tab, i, &word))
            break;
        word.jlpt = app->prefs.show_jlpt ? word.jlpt : 0;
        if (tab == TAB_HISTORY) {
            time_t at = (time_t)word.when;
            struct tm local;
            if (localtime_r(&at, &local))
                snprintf(when, sizeof(when), "%d-%02d-%02d", local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
        }
        bool on = i == list->cursor && app->panel == PANEL_NONE;
        char line[400];
        if (appIsName(&word)) {  // Its kinds and what it is; no star: a name can't be a favorite.
            appNameLine(&word, line, sizeof(line));
            word.gloss = line;
            uiDrawWordRow(x, y, w, &word, on, false, ROW_PLAIN, when, i);
            continue;
        }
        uiDrawWordRow(x, y, w, &word, on, appIsFavorite(app, word.entry), tab == TAB_HISTORY ? ROW_HISTORY : ROW_LIST, when,
                      i);
    }
    uiHitClip(-100000, 100000);
    uiDrawScrollBar(gfxLayoutWidth() - 12, top, bottom, list->scroll, appListCount(app, tab) * row);
}

// The rows that go over the help line are covered by it.
static void coverEnd(void)
{
    gfxFillRect(0, appListBottom(), gfxLayoutWidth(), FOOTER_H, COLOR_BG);
}

static void centered(float y, int px, FontFace face, const char *text, Color color)
{
    int w = fontTextWidth(face, px, text);
    int x = (gfxLayoutWidth() - w) / 2;
    fontDrawMiddle(face, px, x < MARGIN ? MARGIN : x, y, text, color);
}

static void paragraph(int y, const char *text)
{
    char lines[4][160];
    int px = uiPx(20), count = uiWrapLines(FONT_REGULAR, px, text, 900, lines, 4);
    for (int i = 0; i < count; i++)
        centered((float)(y + i * uiPx(30)), px, FONT_REGULAR, lines[i], COLOR_DIM);
}

// Why the dictionary isn't open, for uiDrawNoData: its title, and what to do in text.
static const char *noDataText(const App *app, char *text, size_t size)
{
    const char *file = app->files[KD_PACKAGE_CORE];
    switch (app->status[KD_PACKAGE_CORE]) {
        case KD_DB_MISSING:
            snprintf(text, size, T("Copy kd2-core-DATE.db to this folder: %s"), app->data_folder);
            return T("The dictionary isn't on the SD card yet.");
        case KD_DB_OLDER:
            snprintf(text, size, T("%s is for an older KaiJisho. Get the data zip of KaiJisho %s at %s and copy its files to %s"), file,
                     KAIJISHO_VERSION, RELEASES, app->data_folder);
            return T("This dictionary is from another version.");
        case KD_DB_NEWER:
            snprintf(text, size,
                     T("%s is for a newer KaiJisho. Update the app, or get the data zip of KaiJisho %s, at %s. The files go to %s"), file,
                     KAIJISHO_VERSION, RELEASES, app->data_folder);
            return T("This dictionary is from another version.");
        default:
            snprintf(text, size, "%s: %s", file, T(appStatusText(app, KD_PACKAGE_CORE)));
            return T("The dictionary can't be opened.");
    }
}

#define BAR_W 600
#define BAR_H 12

// The download under way: how far it is, and a Cancel (B).
static void drawDownloading(int64_t done, int64_t total)
{
    char text[96];
    centered(250.0f, 28, FONT_BOLD, T("Downloading the dictionary..."), COLOR_TEXT);
    if (total > 0)
        snprintf(text, sizeof(text), T("%d of %d MB"), (int)(done / 1000000), (int)((total + 500000) / 1000000));
    else
        snprintf(text, sizeof(text), "%s", T("Looking..."));
    paragraph(300, text);
    int x = (gfxLayoutWidth() - BAR_W) / 2;
    float part = total > 0 ? (float)done / (float)total : 0.0f;
    gfxFillRoundRect(x, 370, BAR_W, BAR_H, BAR_H / 2, COLOR_SURFACE_HI);
    if (part > 0.0f)
        gfxFillRoundRect(x, 370, (int)((float)BAR_W * (part > 1.0f ? 1.0f : part)) + BAR_H, BAR_H, BAR_H / 2, COLOR_ACCENT);
    int w = uiPillWidth("B", T("Cancel"));
    uiDrawPill((gfxLayoutWidth() - w) / 2, 460, w, 46, "B", T("Cancel"), true, HIT_DATA_CANCEL, 0);
}

void uiDrawNoData(App *app, bool button)
{
    int64_t done, total;
    if (button && appDataDownloading(&done, &total)) {
        drawDownloading(done, total);
        return;
    }
    char text[APP_FOLDER_MAX + 400], label[96];
    centered(250.0f, 28, FONT_BOLD, noDataText(app, text, sizeof(text)), COLOR_TEXT);
    paragraph(300, text);
    if (!button)
        return;
    appDataButton(app, label, sizeof(label));
    int a = uiPillWidth("A", label), b = uiPillWidth(NULL, T("Look again")), x = (gfxLayoutWidth() - a - 16 - b) / 2;
    uiDrawPill(x, 460, a, 46, "A", label, true, HIT_DATA_DOWNLOAD, 0);
    uiDrawPill(x + a + 16, 460, b, 46, NULL, T("Look again"), false, HIT_RETRY, 0);
}

// The help line of the Search tab without a dictionary.
const char *uiNoDataHelp(void)
{
    return appDataDownloading(NULL, NULL) ? T("[B] Cancel  [ZL][ZR] Tabs  [+] Menu")
                                          : T("[A] Download  [ZL][ZR] Tabs  [+] Menu");
}

static int drawAsk(App *app, int right)
{
    static const char *const NAMES[] = {N_("Japanese"), N_("English")};  // KD_ASK_JAPANESE, KD_ASK_ENGLISH.
    int ways = 2, x = right;
    for (int i = ways - 1; i >= 0; i--) {
        int w = uiPillWidth(NULL, T(NAMES[i]));
        x -= w;
        uiDrawPill(x, BOX_Y + 5, w, BOX_H - 10, NULL, T(NAMES[i]), (int)app->ask == i, HIT_ASK, i);
        x -= 8;
    }
    return x;
}

static void drawBox(App *app)
{
    int right = drawAsk(app, gfxLayoutWidth() - MARGIN) - 10, x = MARGIN, w = right - x;
    gfxFillRoundRect(x, BOX_Y, w, BOX_H, BOX_H / 2, COLOR_SURFACE);
    float cy = (float)BOX_Y + (float)BOX_H / 2.0f;
    gfxArc((float)x + 27.0f, cy - 2.0f, 8.0f, 2.5f, 0.0f, 6.2832f, COLOR_DIM);
    gfxLine((float)x + 33.0f, cy + 4.0f, (float)x + 39.0f, cy + 10.0f, 2.5f, COLOR_DIM);
    int tx = x + 54, key_x = right - 20 - uiButtonWidth("Y");
    gfxSetClip(tx, BOX_Y, key_x - tx - 10, BOX_H);
    if (app->query[0])
        fontDrawMiddle(FONT_REGULAR, uiPx(24), tx, cy, app->query, COLOR_TEXT);
    else
        fontDrawMiddle(FONT_REGULAR, uiPanelPx(21), tx, cy, T("Japanese, romaji or a meaning"), COLOR_FAINT);
    gfxResetClip();
    uiDrawButton(key_x, cy, "Y", COLOR_SURFACE_HI, COLOR_TEXT);
    uiHitAdd(x, BOX_Y, w, BOX_H, HIT_SEARCH, 0);
}

static void drawWelcome(void)
{
    centered(300.0f, 72, FONT_BOLD, "\xE8\xBE\x9E\xE6\x9B\xB8", COLOR_SURFACE_HI);  // 辞書
    paragraph(390, T("Write in Japanese, in romaji (taberu, kōhī) or in English. Conjugated words are found too."));
}

void uiDrawSearch(App *app, uint64_t now_ns)
{
    const char *help = T("[A] Open  [RS] Page  [Y] Search  [X] Favorite  [L][R] Language  [ZL][ZR] Tabs  [+] Menu");
    ListWord on;
    if (appListWord(app, TAB_SEARCH, app->search_list.cursor, &on) && appIsName(&on))  // No page, nor a favorite.
        help = T("[A] What it is  [RS] Page  [Y] Search  [L][R] Language  [ZL][ZR] Tabs  [+] Menu");
    if (app->opened && app->status[KD_PACKAGE_CORE] != KD_DB_OK) {
        uiDrawNoData(app, true);
        uiDrawFooter(uiNoDataHelp());
        return;
    }
    if (app->searching || !app->opened) {
        uiDrawSpinner((float)gfxLayoutWidth() / 2.0f, 340.0f, 22.0f, now_ns, COLOR_ACCENT);
    } else if (app->results && app->results->count) {
        drawRows(app, TAB_SEARCH);
    } else if (app->query[0]) {
        centered(320.0f, uiPx(26), FONT_BOLD, T("No words found."), COLOR_TEXT);
        paragraph(320 + uiPx(46), T("Try another spelling, or the other language."));
    } else {
        drawWelcome();
    }
    gfxFillRect(0, HEADER_H, gfxLayoutWidth(), SEARCH_TOP - HEADER_H, COLOR_BG);
    drawBox(app);
    coverEnd();
    uiDrawFooter(help);
}

void uiDrawWords(App *app)
{
    bool history = app->tab == TAB_HISTORY;
    if (appListCount(app, app->tab)) {
        drawRows(app, app->tab);
        gfxFillRect(0, HEADER_H, gfxLayoutWidth(), LIST_TOP - HEADER_H, COLOR_BG);
    } else {
        centered(300.0f, uiPx(26), FONT_BOLD, history ? T("No words yet.") : T("No favorites yet."), COLOR_TEXT);
        paragraph(300 + uiPx(46), history ? T("The words you open are kept here.") : T("X on a word, or holding a finger on it, keeps it here."));
    }
    coverEnd();
    uiDrawFooter(history ? T("[A] Open  [RS] Page  [X] Remove  [Y] Search  [ZL][ZR] Tabs  [+] Menu")
                         : T("[A] Open  [RS] Page  [X] Remove  [-] Order  [Y] Search  [ZL][ZR] Tabs  [+] Menu"));
}
