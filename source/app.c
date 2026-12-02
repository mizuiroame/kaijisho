// SPDX-License-Identifier: AGPL-3.0-or-later
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "applog.h"
#include "buttons.h"
#include "gfx.h"
#include "lang.h"
#include "languages.h"
#include "theme.h"
#include "ui_hit.h"

#define PAGE_ROWS 6
#define CONFIG_SUFFIX "/config"

void appNotice(App *app, NoticeKind kind, const char *text)
{
    noticePush(&app->notices, kind, text, app->now_ns);
}

// --- Start and end ---

// The databases are next to the config folder, so an update of the app doesn't touch them.
static void setDataFolder(App *app)
{
    size_t size = strlen(app->folder), suffix = strlen(CONFIG_SUFFIX);
    if (size > suffix && strcmp(app->folder + size - suffix, CONFIG_SUFFIX) == 0)
        size -= suffix;
    snprintf(app->data_folder, sizeof(app->data_folder), "%.*s/data", (int)size, app->folder);
}

void appOpenData(App *app)
{
    kdWorkerFree(app->worker);
    app->worker = NULL;
    app->deck_ticket = 0;  // A deck not written yet went with the worker.
    app->opened = app->index_asked = app->searching = false;
    kdKanjiIndexFree(app->index);
    app->index = NULL;
    kdResultsFree(app->results);
    app->results = NULL;
    kdResultsFree(app->names_only);
    app->names_only = NULL;
    kdDetailFree(app->detail);  // Its tags are numbers of the database just closed.
    app->detail = NULL;
    app->view = VIEW_HOME;
    app->nav_count = 0;
    app->query[0] = 0;
    app->drawing = app->pen_down = app->touch_drawing = app->hand_waiting = false;
    app->ink.count = app->found_count = 0;
    const char *files[KD_PACKAGES];
    kdFilesFind(app->data_folder, app->files);
    // Meanings are English only: other languages' glosses have owners of their own (docs/legal.md). A Spanish
    // package made locally by tools/build_db.py is never opened by the app.
    app->files[KD_PACKAGE_SPANISH][0] = 0;
    for (int i = 0; i < KD_PACKAGES; i++)
        files[i] = app->files[i];
    app->worker = kdWorkerNew(app->data_folder, files);
    if (!app->worker)
        appNotice(app, NOTICE_ERROR, T("The dictionary couldn't be started."));
}

static void applyLanguage(App *app)
{
    char folder[APP_FOLDER_MAX + 8];
    snprintf(folder, sizeof(folder), "%s/lang", app->folder);
    languagesFind(folder);
    if (!languageUse(app->prefs.language))
        snprintf(app->prefs.language, sizeof(app->prefs.language), "en");
}

static void loadList(App *app, WordList *list, const char *name, int max)
{
    char path[APP_FOLDER_MAX + 32];
    snprintf(path, sizeof(path), "%s/%s", app->folder, name);
    wordListInit(list, path, max);
    if (!wordListLoad(list))
        appNotice(app, NOTICE_ERROR, T("A list of words couldn't be read from the SD card."));
}

void appInit(App *app, const char *folder)
{
    memset(app, 0, sizeof(*app));
    snprintf(app->folder, sizeof(app->folder), "%s", folder);
    setDataFolder(app);
    appLogSetFolder(folder);
    prefsDefaults(&app->prefs);
    char path[APP_FOLDER_MAX + 32];
    snprintf(path, sizeof(path), "%s/settings.txt", folder);
    prefsLoad(&app->prefs, path);
    themeApply(app->prefs.accent);
    applyLanguage(app);
    loadList(app, &app->favorites, "favorites.txt", FAVORITES_MAX);
    loadList(app, &app->history, "history.txt", HISTORY_MAX);
    appSortFavorites(app);
    app->ask = app->prefs.start_english ? KD_ASK_ENGLISH : KD_ASK_JAPANESE;
    appOpenData(app);
    appDataStart(app);
}

void appFree(App *app)
{
    kdWorkerFree(app->worker);
    kdResultsFree(app->results);
    kdResultsFree(app->names_only);
    kdDetailFree(app->detail);
    kdKanjiPageFree(app->kanji);
    kdKanjiIndexFree(app->index);
    wordListFree(&app->favorites);
    wordListFree(&app->history);
    free(app->order);
    memset(app, 0, sizeof(*app));
}

// Scrolls what's on screen by pixels (a finger's drag, or its glide).
static void scrollBy(App *app, int by, const HitRegion *from)
{
    if (app->view != VIEW_HOME)
        appPageScroll(app, by);
    else if (app->tab == TAB_KANJI)
        appKanjiScroll(app, from ? (Pane)from->arg : app->pane, by);
    else
        appListScroll(app, app->tab, by);
}

// The other packages are optional: one of another version is only told.
static void tellOtherVersions(App *app)
{
    KdDbStatus s = app->status[KD_PACKAGE_EXAMPLES];
    if (s == KD_DB_OLDER || s == KD_DB_NEWER)
        appNotice(app, NOTICE_ERROR,
                  T("The example sentences' file is from another version of KaiJisho: they won't be shown."));
}

void appUpdate(App *app, uint64_t now_ns)
{
    app->now_ns = now_ns;
    if (app->worker && !app->opened && kdWorkerStatus(app->worker, app->status)) {
        app->opened = true;
        tellOtherVersions(app);
    }
    if (app->opened && app->tab == TAB_KANJI)
        appKanjiEnter(app);
    appUpdatesTick(app);
    appDataTick(app);
    appDeckTick(app);
    appTakeResults(app);
    appTakePages(app);
    appKanjiTake(app);
    appDrawTake(app);
    int step = kineticStep(&app->kinetic, now_ns);
    if (step && app->panel == PANEL_NONE)
        scrollBy(app, step, NULL);
}

// --- Buttons ---

static void setTab(App *app, HomeTab tab)
{
    kineticStop(&app->kinetic);
    app->tab = tab;
    app->view = VIEW_HOME;
    app->nav_count = 0;
}

static void toggleRowFavorite(App *app, int index)
{
    ListWord word;
    if (!appListWord(app, app->tab, index, &word) || appIsName(&word))  // A name can't be a favorite.
        return;
    char head[96], reading[96], gloss[256];  // The list they're in may change.
    kdCopy(head, sizeof(head), word.head, strlen(word.head));
    kdCopy(reading, sizeof(reading), word.reading, strlen(word.reading));
    kdCopy(gloss, sizeof(gloss), word.gloss, strlen(word.gloss));
    word.head = head;
    word.reading = reading;
    word.gloss = gloss;
    appToggleFavorite(app, &word);
}

static void removeHistoryRow(App *app)
{
    wordListRemove(&app->history, app->history_list.cursor);
    appListMove(app, TAB_HISTORY, 0);
    appSaveList(app, &app->history);
}

static void nextAsk(App *app, int by)
{
    int way = (int)app->ask + by;
    if (way == KD_ASK_JAPANESE || way == KD_ASK_ENGLISH)
        appSetAsk(app, (KdAsk)way);
}

static void sortFavorites(App *app)
{
    app->prefs.favorites_by_reading = !app->prefs.favorites_by_reading;
    app->favorites_list = (List){0, 0};
    appSortFavorites(app);
    appSaveSettings(app);
}

static void listButtons(App *app, uint64_t pressed)
{
    int cursor = appList(app, app->tab)->cursor;
    if (pressed & HidNpadButton_A)
        appOpenRow(app, app->tab, cursor);
    else if ((pressed & HidNpadButton_X) && app->tab == TAB_HISTORY)
        removeHistoryRow(app);
    else if (pressed & HidNpadButton_X)
        toggleRowFavorite(app, cursor);
    else if (pressed & HidNpadButton_Y)
        appTypeSearch(app);
    else if ((pressed & HidNpadButton_Minus) && app->tab == TAB_FAVORITES)
        sortFavorites(app);
    else if ((pressed & (HidNpadButton_L | HidNpadButton_R)) && app->tab == TAB_SEARCH)
        nextAsk(app, pressed & HidNpadButton_L ? -1 : 1);
    else if (pressed & (BUTTONS_UP | BUTTONS_DOWN))
        appListMove(app, app->tab, pressed & BUTTONS_UP ? -1 : 1);
    else if (pressed & (BUTTONS_PAGE_UP | BUTTONS_PAGE_DOWN))
        appListMove(app, app->tab, pressed & BUTTONS_PAGE_UP ? -PAGE_ROWS : PAGE_ROWS);
}

// Without a usable dictionary, the Search and Kanji tabs offer its download: A starts it, B stops it.
static bool noDataButtons(App *app, uint64_t pressed)
{
    bool offered = app->tab == TAB_SEARCH || (app->tab == TAB_KANJI && !app->drawing);
    if (!offered || !app->opened || app->status[KD_PACKAGE_CORE] == KD_DB_OK)
        return false;
    if ((pressed & HidNpadButton_A) && !appDataBusy())
        appDataDownload(app);
    else if ((pressed & HidNpadButton_B) && appDataDownloading(NULL, NULL))
        appDataCancel(app);
    else
        return false;
    return true;
}

static void homeButtons(App *app, uint64_t pressed)
{
    if (noDataButtons(app, pressed))
        return;
    if (pressed & HidNpadButton_ZL)
        setTab(app, (HomeTab)((app->tab + TAB_COUNT - 1) % TAB_COUNT));
    else if (pressed & HidNpadButton_ZR)
        setTab(app, (HomeTab)((app->tab + 1) % TAB_COUNT));
    else if (app->tab == TAB_KANJI)
        appKanjiButtons(app, pressed);
    else
        listButtons(app, pressed);
}

// The right stick does what the d-pad does (as in KaiPlayer and KaiRadio), except up and down where they have a
// job of their own, said in the help line: paging a list, scrolling a word's or a kanji's page.
uint64_t appRightStickAsDpad(const App *app, uint64_t pressed)
{
    static const uint64_t MAP[4][2] = {{HidNpadButton_StickRLeft, HidNpadButton_Left},
                                       {HidNpadButton_StickRRight, HidNpadButton_Right},
                                       {HidNpadButton_StickRUp, HidNpadButton_Up},
                                       {HidNpadButton_StickRDown, HidNpadButton_Down}};
    bool own_vertical = app->panel == PANEL_NONE && (app->view != VIEW_HOME || app->tab != TAB_KANJI);
    for (int i = 0; i < 4; i++)
        if ((pressed & MAP[i][0]) && !(own_vertical && i >= 2))
            pressed = (pressed & ~MAP[i][0]) | MAP[i][1];
    return pressed;
}

void appHandleButtons(App *app, uint64_t pressed, uint64_t now_ns)
{
    app->now_ns = now_ns;
    pressed = appRightStickAsDpad(app, pressed);
    if (!pressed)
        return;
    if (pressed & ~(uint64_t)BUTTONS_STICKS)
        kineticStop(&app->kinetic);
    if (app->panel != PANEL_NONE)
        appPanelButtons(app, pressed);
    else if (pressed & HidNpadButton_Plus)
        appOpenMenu(app);
    else if (app->view == VIEW_HOME)
        homeButtons(app, pressed);
    else
        appPageButtons(app, pressed);
}

// --- Touch ---

static void tapPanel(App *app, const HitRegion *r)
{
    switch (r->kind) {
        case HIT_OVERLAY_OUT: app->panel = PANEL_NONE; break;
        case HIT_MENU_ITEM: {
            MenuItem rows[MENU_COUNT];
            int count = appMenuRows(app, rows);
            if (r->arg >= 0 && r->arg < count)
                appMenuChoose(app, rows[r->arg]);
            break;
        }
        case HIT_EXIT_ITEM:
            app->quit = r->arg == 0;
            app->panel = PANEL_NONE;
            break;
        case HIT_CONFIRM_ITEM:
            app->confirm_cursor = r->arg;
            appConfirmChoose(app);
            break;
        case HIT_ROW:
        case HIT_ROW_STEP: {
            int row = r->kind == HIT_ROW ? r->arg : r->arg / 2;
            if (row < 0)
                break;
            app->settings_cursor = row;
            appSettingsActivate(app, row, r->kind == HIT_ROW ? 0 : r->arg % 2 ? 1 : -1);
            break;
        }
        case HIT_PANEL_BACK: appSettingsBack(app); break;
        case HIT_PICK:
            if (r->arg >= 0)
                appPickChoose(app, r->arg);
            break;
        default: break;
    }
}

static void tapPage(App *app, const HitRegion *r)
{
    switch (r->kind) {
        case HIT_BACK: appBack(app); break;
        case HIT_FAVORITE: appPageFavorite(app); break;
        case HIT_STEP: appStep(app, r->arg); break;
        case HIT_LINK: appOpenLink(app, r->arg); break;
        case HIT_STROKES: appReplayStrokes(app); break;
        case HIT_SEARCH: appTypeSearch(app); break;
        case HIT_ROW_WORD:
            if (app->view == VIEW_KANJI && app->kanji && r->arg < app->kanji->word_count) {
                app->nav[app->nav_count - 1].link = r->arg;
                appOpenWord(app, app->kanji->words[r->arg].hit.entry);
            }
            break;
        default: break;
    }
}

static void tapHome(App *app, const HitRegion *r)
{
    switch (r->kind) {
        case HIT_TAB: setTab(app, (HomeTab)r->arg); break;
        case HIT_SEARCH: appTypeSearch(app); break;
        case HIT_ASK: appSetAsk(app, (KdAsk)r->arg); break;
        case HIT_ROW_WORD: appOpenRow(app, app->tab, r->arg); break;
        case HIT_COMPONENT:
            app->pane = PANE_COMPONENTS;
            appKanjiToggle(app, r->arg);
            break;
        case HIT_FOUND:
            app->pane = PANE_FOUND;
            app->found_list.cursor = r->arg;
            appDrawOpen(app, r->arg, false);
            break;
        case HIT_KANJI_TYPE: appKanjiType(app); break;
        case HIT_KANJI_CLEAR: appKanjiClear(app); break;
        case HIT_DRAW: appDrawEnter(app, !app->drawing); break;
        case HIT_DRAW_UNDO: appDrawUndo(app); break;
        case HIT_DRAW_CLEAR: appDrawClear(app); break;
        case HIT_RETRY: appOpenData(app); break;
        case HIT_DATA_DOWNLOAD: appDataDownload(app); break;
        case HIT_DATA_CANCEL: appDataCancel(app); break;
        case HIT_ROW_STAR:
            appList(app, app->tab)->cursor = r->arg;
            toggleRowFavorite(app, r->arg);
            break;
        case HIT_ROW_REMOVE:
            app->history_list.cursor = r->arg;
            removeHistoryRow(app);
            break;
        default: break;
    }
}

static void tapped(App *app, const HitRegion *r)
{
    if (r->kind == HIT_NOTICE)
        noticeDismiss(&app->notices, (uint64_t)r->arg, app->now_ns);
    else if (app->panel != PANEL_NONE)
        tapPanel(app, r);
    else if (r->kind == HIT_EXIT) {
        app->panel = PANEL_EXIT;
        app->menu_cursor = 0;
    } else if (r->kind == HIT_MENU_BUTTON)
        appOpenMenu(app);
    else if (app->view == VIEW_HOME)
        tapHome(app, r);
    else
        tapPage(app, r);
}

// A word held: its star, as X.
static void heldRow(App *app, const HitRegion *r)
{
    if (app->panel == PANEL_NONE && app->view == VIEW_HOME && r->kind == HIT_ROW_WORD) {
        appList(app, app->tab)->cursor = r->arg;
        toggleRowFavorite(app, r->arg);
    }
}

// Where a drag that began on r scrolls: a list, a page, or a pane (r's arg). NULL if nothing does.
static const HitRegion *dragArea(const HitRegion *r)
{
    static HitRegion pane;
    if (!r)
        return NULL;
    if (r->kind == HIT_LIST || r->kind == HIT_ROW_WORD || r->kind == HIT_ROW_STAR || r->kind == HIT_ROW_REMOVE ||
        r->kind == HIT_LINK)
        return r;
    if (r->kind != HIT_GRID && r->kind != HIT_COMPONENT && r->kind != HIT_FOUND)
        return NULL;
    pane = *r;
    pane.arg = r->kind == HIT_GRID ? r->arg : r->kind == HIT_FOUND ? PANE_FOUND : PANE_COMPONENTS;
    return &pane;
}

void appHandleTouch(App *app, bool touching, int x, int y, uint64_t now_ns)
{
    app->now_ns = now_ns;
    if (appDrawTouch(app, touching, x, y))
        return;
    TouchEvent e = touchUpdate(&app->touch, touching, x, y, now_ns);
    const HitRegion *r = e.type == TOUCH_NONE ? NULL : uiHitFind(e.start_x, e.start_y);
    switch (e.type) {
        case TOUCH_PRESS: kineticStop(&app->kinetic); break;
        case TOUCH_TAP:
            if (r)
                tapped(app, r);
            break;
        case TOUCH_LONG:
            if (r)
                heldRow(app, r);
            break;
        case TOUCH_DRAG: {
            const HitRegion *area = app->panel == PANEL_NONE ? dragArea(r) : NULL;
            if (!area)
                break;
            if (app->view == VIEW_HOME && app->tab == TAB_KANJI)
                app->pane = area->arg == PANE_FOUND && app->found_count ? PANE_FOUND : PANE_COMPONENTS;
            scrollBy(app, -e.dy, area);
            kineticDrag(&app->kinetic, -e.dy, now_ns);
            break;
        }
        case TOUCH_DRAG_END: kineticRelease(&app->kinetic, now_ns); break;
        default: break;
    }
}
