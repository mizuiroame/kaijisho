// SPDX-License-Identifier: AGPL-3.0-or-later
// The Kanji tab: choosing components at the left, the kanji that have them all at the right.
#include <string.h>

#include "app.h"
#include "buttons.h"
#include "font.h"
#include "gfx.h"
#include "keyboard_system.h"
#include "kd_text.h"
#include "lang.h"

void appKanjiEnter(App *app)
{
    if (!app->index_asked && app->worker) {
        app->index_asked = true;
        kdWorkerIndex(app->worker);
    }
}

// The rarest kanji aren't in the console's fonts: they'd be a list of question marks.
static bool canDraw(uint32_t cp)
{
    char text[8];
    text[kdEncode(cp, text)] = 0;
    return fontCanDraw(FONT_REGULAR, text);
}

void appKanjiSetFound(App *app, const uint32_t *found, int count, bool sorted)
{
    if (count > 0 && found != app->found)
        memcpy(app->found, found, (size_t)count * sizeof(*found));
    app->found_count = 0;
    for (int i = 0; i < count; i++)
        if (canDraw(app->found[i]))
            app->found[app->found_count++] = app->found[i];
    app->found_list = (List){0, 0};
    if (sorted && app->index)
        kdKanjiSort(app->index->kanji, app->index->kanji_count, app->found, app->found_count);
}

static void findByComponents(App *app)
{
    if (!app->index || app->drawing)
        return;
    uint32_t found[KD_KANJI_HITS_MAX];
    appKanjiSetFound(app, found, kdKanjiByComponents(&app->index->components, app->chosen, found, app->possible), true);
}

void appKanjiTake(App *app)
{
    if (!app->worker)
        return;
    KdKanjiIndex *index = kdWorkerTakeIndex(app->worker);
    if (index) {
        kdKanjiIndexFree(app->index);
        app->index = index;
        findByComponents(app);
    }
    KdKanjiFound *found = kdWorkerTakeReading(app->worker);
    if (found && found->ticket == app->reading_ticket && app->reading[0]) {
        appKanjiSetFound(app, found->found, found->count, true);
        app->pane = found->count ? PANE_FOUND : PANE_COMPONENTS;
        if (!found->count)
            appNotice(app, NOTICE_INFO, T("No kanji is read so."));
    }
    kdKanjiFoundFree(found);
}

void appKanjiClear(App *app)
{
    memset(app->chosen, 0, sizeof(app->chosen));
    app->chosen_count = 0;
    app->reading[0] = 0;
    app->pane = PANE_COMPONENTS;
    findByComponents(app);
}

void appKanjiToggle(App *app, int component)
{
    if (!app->index || component < 0 || component >= app->index->components.count)
        return;
    if (app->reading[0])  // By components again.
        appKanjiClear(app);
    if (!app->possible[component])
        return;
    app->chosen[component] = !app->chosen[component];
    app->chosen_count += app->chosen[component] ? 1 : -1;
    app->grid.cursor = component;
    findByComponents(app);
}

void appKanjiType(App *app)
{
    char typed[sizeof(app->reading)];
    SystemKeyboardResult result = systemKeyboardInput(T("A reading, in kana or romaji"), app->reading, typed,
                                                      sizeof(typed), 20);
    if (result == SYSTEM_KEYBOARD_UNAVAILABLE)
        appNotice(app, NOTICE_ERROR, T("The keyboard couldn't be opened."));
    if (result != SYSTEM_KEYBOARD_OK || !typed[strspn(typed, " ")] || !app->worker)
        return;
    appKanjiClear(app);
    kdCopy(app->reading, sizeof(app->reading), typed, strlen(typed));
    app->reading_ticket = kdWorkerReading(app->worker, app->reading);
}

typedef struct {
    List *list;
    int count, columns, cell;
} Grid;

static Grid gridOf(App *app, Pane pane)
{
    if (pane == PANE_FOUND)
        return (Grid){&app->found_list, app->found_count, FOUND_COLUMNS, FOUND_CELL};
    return (Grid){&app->grid, app->index ? app->index->components.count : 0, GRID_COLUMNS, GRID_CELL};
}

void appKanjiScroll(App *app, Pane pane, int by)
{
    Grid g = gridOf(app, pane);
    int rows = (g.count + g.columns - 1) / g.columns;
    int most = rows * g.cell - (appListBottom() - GRID_TOP);
    g.list->scroll += by;
    g.list->scroll = g.list->scroll > most ? most : g.list->scroll;
    g.list->scroll = g.list->scroll < 0 ? 0 : g.list->scroll;
}

static void moveTo(App *app, Grid g, int cursor)
{
    if (cursor < 0 || cursor >= g.count)
        return;
    g.list->cursor = cursor;
    int top = cursor / g.columns * g.cell, visible = appListBottom() - GRID_TOP;
    if (top < g.list->scroll)
        appKanjiScroll(app, app->pane, top - g.list->scroll);
    else if (top + g.cell > g.list->scroll + visible)
        appKanjiScroll(app, app->pane, top + g.cell - visible - g.list->scroll);
}

static void move(App *app, uint64_t pressed)
{
    if (app->drawing && app->pane != PANE_FOUND)
        return;
    Grid g = gridOf(app, app->pane);
    int at = g.list->cursor, column = g.columns ? at % g.columns : 0;
    if (pressed & (HidNpadButton_Left | HidNpadButton_StickLLeft)) {
        if (column > 0)
            moveTo(app, g, at - 1);
        else if (app->pane == PANE_FOUND)
            app->pane = PANE_COMPONENTS;
    } else if (pressed & (HidNpadButton_Right | HidNpadButton_StickLRight)) {
        if (column + 1 < g.columns && at + 1 < g.count)
            moveTo(app, g, at + 1);
        else if (app->pane == PANE_COMPONENTS && app->found_count)
            app->pane = PANE_FOUND;
    } else if (pressed & BUTTONS_UP) {
        moveTo(app, g, at - g.columns);
    } else if (pressed & BUTTONS_DOWN) {
        moveTo(app, g, at + g.columns < g.count ? at + g.columns : at / g.columns < (g.count - 1) / g.columns
                                                                       ? g.count - 1
                                                                       : at);
    }
}

void appKanjiButtons(App *app, uint64_t pressed)
{
    if (appDrawButtons(app, pressed))
        return;
    if (pressed & HidNpadButton_A) {
        if (app->pane == PANE_COMPONENTS)
            appKanjiToggle(app, app->grid.cursor);
        else if (app->found_list.cursor < app->found_count)
            appOpenKanji(app, app->found[app->found_list.cursor]);
    } else if (pressed & (HidNpadButton_X | HidNpadButton_B)) {
        appKanjiClear(app);
    } else if (pressed & HidNpadButton_Y) {
        appKanjiType(app);
    } else if (pressed & HidNpadButton_L) {
        app->pane = PANE_COMPONENTS;
    } else if ((pressed & HidNpadButton_R) && app->found_count) {
        app->pane = PANE_FOUND;
    } else {
        move(app, pressed);
    }
}
