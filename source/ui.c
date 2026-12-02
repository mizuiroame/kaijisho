// SPDX-License-Identifier: AGPL-3.0-or-later
// What's on screen: the header with its tabs, the view, the panel over it and the notices.
#include "ui.h"

#include "lang.h"
#include "ui_buttons.h"
#include "ui_common.h"
#include "ui_hit.h"
#include "ui_notice.h"

#define TAB_GAP 28
#define TAB_GAP_MIN 14
#define TAB_PX 20
#define TAB_MIDDLE 28.5f
#define HINT_GAP 14
#define HEADER_GAP 16

static const char *const TAB_NAMES[TAB_COUNT] = {N_("Search"), N_("Kanji"), N_("Favorites"), N_("History")};

static void drawTabs(const App *app, int left, int right)
{
    int widths[TAB_COUNT], names = 0;
    for (int i = 0; i < TAB_COUNT; i++) {
        widths[i] = fontTextWidth((int)app->tab == i ? FONT_BOLD : FONT_REGULAR, TAB_PX, T(TAB_NAMES[i]));
        names += widths[i];
    }
    int first = left + HEADER_GAP + HINT_GAP + uiButtonWidth("ZL");
    int room = right - HEADER_GAP - HINT_GAP - uiButtonWidth("ZR") - first;
    int gap = TAB_GAP;
    if (names + gap * (TAB_COUNT - 1) > room)
        gap = (room - names) / (TAB_COUNT - 1);
    gap = gap < TAB_GAP_MIN ? TAB_GAP_MIN : gap;
    int total = names + gap * (TAB_COUNT - 1), x = (gfxLayoutWidth() - total) / 2, last = first + room - total;
    x = x > last ? last : x;
    x = x < first ? first : x;
    uiDrawButton(x - HINT_GAP - uiButtonWidth("ZL"), TAB_MIDDLE, "ZL", COLOR_SURFACE_HI, COLOR_DIM);
    for (int i = 0; i < TAB_COUNT; i++) {
        bool active = (int)app->tab == i;
        fontDraw(active ? FONT_BOLD : FONT_REGULAR, TAB_PX, x, 18, T(TAB_NAMES[i]), active ? COLOR_TEXT : COLOR_DIM);
        uiHitAdd(x - gap / 2, 4, widths[i] + gap, HEADER_H - 8, HIT_TAB, i);
        if (active)
            gfxFillRoundRect(x, 48, widths[i], 3, 1, COLOR_ACCENT);
        x += widths[i] + gap;
    }
    uiDrawButton(x - gap + HINT_GAP, TAB_MIDDLE, "ZR", COLOR_SURFACE_HI, COLOR_DIM);
}

static void drawHome(App *app, uint64_t now_ns)
{
    if (app->tab == TAB_SEARCH)
        uiDrawSearch(app, now_ns);
    else if (app->tab == TAB_KANJI)
        uiDrawKanjiTab(app, now_ns);
    else
        uiDrawWords(app);
    gfxFillRect(0, 0, gfxLayoutWidth(), HEADER_H, COLOR_BG);
    int title_end = uiDrawHeader("KaiJisho");
    int status_x = uiDrawStatus(&app->sys, app->prefs.clock_24h, gfxLayoutWidth() - MARGIN, 18, COLOR_TEXT, COLOR_DIM);
    drawTabs(app, title_end, status_x);
}

void uiDraw(App *app, uint64_t now_ns)
{
    uiHitReset();
    uiSetTextScale(prefsTextScale(&app->prefs));
    gfxClear(COLOR_BG);
    if (app->view == VIEW_HOME)
        drawHome(app, now_ns);
    else if (app->view == VIEW_WORD)
        uiDrawWordPage(app, now_ns);
    else
        uiDrawKanjiPage(app, now_ns);
    if (app->panel != PANEL_NONE)
        uiDrawPanel(app);
    NoticeView views[NOTICE_STACK + 1];
    uiDrawNotices(views, noticeVisible(&app->notices, now_ns, views));
}
