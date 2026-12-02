// SPDX-License-Identifier: AGPL-3.0-or-later
// The + menu, Settings in pages, and the questions.
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "buttons.h"
#include "lang.h"
#include "languages.h"
#include "theme.h"

enum {
    S_OPEN_SEARCH,
    S_OPEN_DISPLAY,
    S_OPEN_DATA,
    S_OPEN_ABOUT,
    S_START,
    S_HISTORY,
    S_EXAMPLES,
    S_JLPT,
    S_LANGUAGE,
    S_ACCENT,
    S_TEXT,
    S_CLOCK,
    S_INFO,
    S_FOLDER,
    S_RETRY,
    S_SOURCES,
    S_CREDITS,
    S_UPDATE_AUTO,
    S_UPDATE_NOW,
    S_DATA_LOOK,
    S_DATA_DOWNLOAD,
    S_DATA_NAMES,
};

// --- The + menu ---

int appMenuRows(const App *app, MenuItem *out)
{
    int n = 0;
    out[n++] = MENU_SEARCH;
    if (app->opened && app->status[KD_PACKAGE_CORE] != KD_DB_OK)
        out[n++] = MENU_RETRY;
    if (app->view == VIEW_HOME && app->tab == TAB_FAVORITES && app->favorites.count) {
        out[n++] = MENU_SORT_FAVORITES;
        out[n++] = MENU_EXPORT_FAVORITES;
        out[n++] = MENU_EXPORT_DECK;
        out[n++] = MENU_CLEAR_FAVORITES;
    }
    if (app->view == VIEW_HOME && app->tab == TAB_HISTORY && app->history.count)
        out[n++] = MENU_CLEAR_HISTORY;
    out[n++] = MENU_SETTINGS;
    out[n++] = MENU_EXIT;
    return n;
}

void appOpenMenu(App *app)
{
    app->panel = PANEL_MENU;
    app->menu_cursor = 0;
}

static void confirm(App *app, Confirm what)
{
    app->panel = PANEL_CONFIRM;
    app->confirm = what;
    app->confirm_cursor = 1;  // Cancel.
}

void appMenuChoose(App *app, MenuItem item)
{
    app->panel = PANEL_NONE;
    switch (item) {
        case MENU_SEARCH: appTypeSearch(app); break;
        case MENU_RETRY: appOpenData(app); break;
        case MENU_SORT_FAVORITES:
            app->prefs.favorites_by_reading = !app->prefs.favorites_by_reading;
            appSortFavorites(app);
            appSaveSettings(app);
            break;
        case MENU_EXPORT_FAVORITES: appExportFavorites(app); break;
        case MENU_EXPORT_DECK: appExportDeck(app); break;
        case MENU_CLEAR_FAVORITES: confirm(app, CONFIRM_FAVORITES); break;
        case MENU_CLEAR_HISTORY: confirm(app, CONFIRM_HISTORY); break;
        case MENU_SETTINGS:
            app->panel = PANEL_SETTINGS;
            app->settings_page = SET_MAIN;
            app->settings_cursor = 0;
            break;
        case MENU_EXIT:
            app->panel = PANEL_EXIT;
            app->menu_cursor = 0;
            break;
        case MENU_COUNT: break;
    }
}

void appConfirmChoose(App *app)
{
    app->panel = PANEL_NONE;
    if (app->confirm_cursor != 0)
        return;
    if (app->confirm == CONFIRM_HISTORY) {
        wordListClear(&app->history);
        app->history_list = (List){0, 0};
        appSaveList(app, &app->history);
    } else {
        wordListClear(&app->favorites);
        app->favorites_list = (List){0, 0};
        appSortFavorites(app);
        appSaveList(app, &app->favorites);
    }
}

// --- Settings ---

const char *appSettingsTitle(const App *app)
{
    static const char *const TITLES[] = {N_("Settings"), N_("Search"),  N_("Display"), N_("Data"),
                                         N_("About"),    N_("Sources"), N_("Credits and licenses")};
    return TITLES[app->settings_page];
}

const char *appStatusText(const App *app, KdPackage package)
{
    static const char *const TEXTS[] = {N_("Open"), N_("Not there"), N_("Damaged"), N_("For a newer KaiJisho"),
                                        N_("For an older KaiJisho"), N_("Another file")};
    if (!app->opened)
        return N_("Opening...");
    return TEXTS[app->status[package]];
}

static PanelRow *add(PanelRow *rows, int *count, int id, RowKind kind, const char *label, const char *help)
{
    PanelRow *r = &rows[(*count)++];
    *r = (PanelRow){.id = id, .kind = kind, .label = label, .help = help};
    return r;
}

static void setName(PanelRow *r, const char *english)
{
    snprintf(r->value, sizeof(r->value), "%s", english);
    r->value_is_name = true;
}

static const char *onOff(bool on)
{
    return on ? N_("On") : N_("Off");
}

static int mainRows(PanelRow *rows)
{
    int n = 0;
    add(rows, &n, S_OPEN_SEARCH, ROW_OPEN, N_("Search"), N_("How words are looked for, and what a word's page shows."));
    add(rows, &n, S_OPEN_DISPLAY, ROW_OPEN, N_("Display"), N_("Language, colors, text size and clock."));
    add(rows, &n, S_OPEN_DATA, ROW_OPEN, N_("Data"), N_("The dictionary's files on the SD card."));
    PanelRow *about = add(rows, &n, S_OPEN_ABOUT, ROW_OPEN, N_("About"),
                          N_("The version, where the dictionary comes from, and licenses."));
    snprintf(about->value, sizeof(about->value), "KaiJisho %s", KAIJISHO_VERSION);
    return n;
}

static int searchRows(const App *app, PanelRow *rows)
{
    int n = 0;
    const Prefs *p = &app->prefs;
    setName(add(rows, &n, S_START, ROW_STEP, N_("A new search"),
                N_("What letters typed are taken as first. Japanese letters are always Japanese.")),
            p->start_english ? N_("A meaning") : N_("Romaji"));
    setName(add(rows, &n, S_HISTORY, ROW_STEP, N_("History"), N_("Keeps the words you open, on the SD card.")),
            onOff(p->keep_history));
    setName(add(rows, &n, S_EXAMPLES, ROW_STEP, N_("Example sentences"), N_("On a word's page, with their authors.")),
            onOff(p->show_examples));
    setName(add(rows, &n, S_JLPT, ROW_STEP, N_("JLPT levels"),
                N_("Estimates: there are no official lists. See About, Sources.")),
            onOff(p->show_jlpt));
    return n;
}

static int displayRows(const App *app, PanelRow *rows)
{
    static const char *const SIZES[PREFS_TEXT_SIZES] = {N_("Small"), N_("Medium"), N_("Large")};
    int n = 0;
    const Prefs *p = &app->prefs;
    PanelRow *r = add(rows, &n, S_LANGUAGE, ROW_STEP, N_("Language"),
                      N_("KaiJisho's language. Meanings stay in English; example sentences use it when Tatoeba "
                         "has them."));
    snprintf(r->value, sizeof(r->value), "%s", languageName(languageIndex(p->language)));
    setName(add(rows, &n, S_ACCENT, ROW_STEP, N_("Accent color"), N_("The color of the chosen row and the marks.")),
            themeAccentName(p->accent));
    setName(add(rows, &n, S_TEXT, ROW_STEP, N_("Text size"), N_("Of the lists, the pages and the menus.")), SIZES[p->text_size]);
    setName(add(rows, &n, S_CLOCK, ROW_STEP, N_("Clock"), N_("The time at the top right.")),
            p->clock_24h ? N_("24-hour") : N_("12-hour"));
    return n;
}

// The proper names: their date once they're there; until then, A downloads them (they're optional).
static void namesRow(const App *app, PanelRow *rows, int *n)
{
    static const char *const HELP = N_("Names of people and places (JMnedict), shown after the words when you search. "
                                       "Optional.");
    const KdDb *db = appHasNames(app) && app->worker ? kdWorkerDb(app->worker, KD_PACKAGE_NAMES) : NULL;
    PanelRow *r = add(rows, n, db ? S_INFO : S_DATA_NAMES, db ? ROW_INFO : ROW_ACTION, N_("Proper names"), HELP);
    if (db)
        snprintf(r->value, sizeof(r->value), "%s", kdDbDate(db));
    else
        appDataNamesValue(app, r->value, sizeof(r->value));
}

static int dataRows(const App *app, PanelRow *rows)
{
    static const char *const LABELS[] = {N_("Dictionary"), N_("Example sentences")};  // The Spanish package isn't used.
    int n = 0;
    for (int i = KD_PACKAGE_CORE; i <= KD_PACKAGE_EXAMPLES; i++) {
        PanelRow *r = add(rows, &n, S_INFO, ROW_INFO, LABELS[i],
                          N_("The file's date is that of the JMdict it was made from."));
        const KdDb *db = app->opened && app->worker ? kdWorkerDb(app->worker, (KdPackage)i) : NULL;
        if (db)
            snprintf(r->value, sizeof(r->value), "%s", kdDbDate(db));
        else
            setName(r, appStatusText(app, (KdPackage)i));
    }
    namesRow(app, rows, &n);
    appDataLookValue(app, add(rows, &n, S_DATA_LOOK, ROW_ACTION, N_("Look for new data"),
                              N_("Asks GitHub whether there are newer dictionary files. Nothing else is sent."))->value,
                     sizeof(rows->value));
    appDataDownloadValue(app, add(rows, &n, S_DATA_DOWNLOAD, ROW_ACTION, N_("Download"),
                                  N_("Gets the newer files, checked against GitHub's SHA-256. B stops it."))->value,
                         sizeof(rows->value));
    PanelRow *folder = add(rows, &n, S_FOLDER, ROW_INFO, N_("Folder"), N_("Where the files are looked for."));
    kdCopy(folder->value, sizeof(folder->value), app->data_folder, strlen(app->data_folder));
    add(rows, &n, S_RETRY, ROW_OPEN, N_("Look again"), N_("After copying files to the folder."));
    return n;
}

// As KaiCards' About: credits, then the update check. Sources first: the dictionary's own credits.
static int aboutRows(const App *app, PanelRow *rows)
{
    int n = 0;
    add(rows, &n, S_SOURCES, ROW_OPEN, N_("Sources"), N_("Where the dictionary comes from."));
    add(rows, &n, S_CREDITS, ROW_OPEN, N_("Credits and licenses"), N_("What KaiJisho is made with."));
    setName(add(rows, &n, S_UPDATE_AUTO, ROW_STEP, N_("Look for new versions"),
                N_("Asks GitHub once a day whether there's a newer KaiJisho, and says so. Nothing else is sent.")),
            onOff(app->prefs.update_check));
    PanelRow *now = add(rows, &n, S_UPDATE_NOW, ROW_ACTION, N_("New version"),
                        N_("A looks for one now, or installs the one found (checked against GitHub's SHA-256)."));
    appUpdatesValue(app, now->value, sizeof(now->value));
    return n;
}

int appSettingsRows(App *app, PanelRow *rows)
{
    switch (app->settings_page) {
        case SET_MAIN: return mainRows(rows);
        case SET_SEARCH: return searchRows(app, rows);
        case SET_DISPLAY: return displayRows(app, rows);
        case SET_DATA: return dataRows(app, rows);
        case SET_ABOUT: return aboutRows(app, rows);
        default: return 0;  // Drawn as text (ui_panels.c).
    }
}

void appSaveSettings(App *app)
{
    char path[APP_FOLDER_MAX + 32];
    snprintf(path, sizeof(path), "%s/settings.txt", app->folder);
    if (!prefsSave(&app->prefs, path))
        appNotice(app, NOTICE_ERROR, T("The settings couldn't be saved on the SD card."));
}

static void openPage(App *app, SettingsPage page)
{
    app->settings_page = page;
    app->settings_cursor = 0;
}

void appSettingsBack(App *app)
{
    SettingsPage page = app->settings_page;
    if (page == SET_MAIN) {
        app->panel = PANEL_NONE;
    } else if (page == SET_SOURCES || page == SET_CREDITS) {  // Back on the row it was opened from.
        openPage(app, SET_ABOUT);
        app->settings_cursor = page - SET_SOURCES;
    } else {
        openPage(app, SET_MAIN);
        app->settings_cursor = page - SET_SEARCH;  // The row it was opened from.
    }
}

static int wrap(int v, int by, int count)
{
    return ((v + by) % count + count) % count;
}

// Changes a value of Settings by dir (1 from A or a tap).
static void change(App *app, int id, int dir)
{
    Prefs *p = &app->prefs;
    switch (id) {
        case S_START: p->start_english = !p->start_english; break;
        case S_HISTORY: p->keep_history = !p->keep_history; break;
        case S_EXAMPLES: p->show_examples = !p->show_examples; break;
        case S_JLPT: p->show_jlpt = !p->show_jlpt; break;
        case S_ACCENT:
            p->accent = wrap(p->accent, dir, THEME_ACCENT_COUNT);
            themeApply(p->accent);
            break;
        case S_TEXT: p->text_size = wrap(p->text_size, dir, PREFS_TEXT_SIZES); break;
        case S_CLOCK: p->clock_24h = !p->clock_24h; break;
        case S_UPDATE_AUTO: p->update_check = !p->update_check; break;
        case S_LANGUAGE:  // Left and right go through the languages, as in the other Kai apps.
            appPickChoose(app, wrap(languageIndex(p->language), dir, languagesCount()));  // It saves.
            return;
        default: return;
    }
    appSaveSettings(app);
}

void appSettingsActivate(App *app, int index, int dir)
{
    PanelRow rows[PANEL_ROWS_MAX];
    int count = appSettingsRows(app, rows);
    if (index < 0 || index >= count)
        return;
    switch (rows[index].id) {
        case S_OPEN_SEARCH: openPage(app, SET_SEARCH); break;
        case S_OPEN_DISPLAY: openPage(app, SET_DISPLAY); break;
        case S_OPEN_DATA: openPage(app, SET_DATA); break;
        case S_OPEN_ABOUT: openPage(app, SET_ABOUT); break;
        case S_SOURCES: openPage(app, SET_SOURCES); break;
        case S_CREDITS: openPage(app, SET_CREDITS); break;
        case S_RETRY: appOpenData(app); break;
        case S_UPDATE_NOW: appUpdatesActivate(app); break;
        case S_DATA_LOOK: appDataLook(app); break;
        case S_DATA_DOWNLOAD: appDataDownload(app); break;
        case S_DATA_NAMES: appDataGetNames(app); break;
        default: change(app, rows[index].id, dir ? dir : 1); break;
    }
}

void appPickChoose(App *app, int index)
{
    app->panel = PANEL_SETTINGS;
    if (index < 0 || index >= languagesCount())
        return;
    snprintf(app->prefs.language, sizeof(app->prefs.language), "%s", languageId(index));
    if (!languageUse(app->prefs.language))
        appNotice(app, NOTICE_ERROR, T("That language couldn't be read."));
    appSaveSettings(app);
    appPageReload(app);
}

// --- Buttons ---

static int moved(int cursor, uint64_t pressed, int count)
{
    if (count <= 0)
        return 0;
    return pressed & BUTTONS_UP ? wrap(cursor, -1, count) : pressed & BUTTONS_DOWN ? wrap(cursor, 1, count) : cursor;
}

static void menuButtons(App *app, uint64_t pressed)
{
    MenuItem rows[MENU_COUNT];
    int count = appMenuRows(app, rows);
    app->menu_cursor = moved(app->menu_cursor, pressed, count);
    if (pressed & HidNpadButton_A)
        appMenuChoose(app, rows[app->menu_cursor]);
    else if (pressed & HidNpadButton_B)
        app->panel = PANEL_NONE;
    else if (pressed & HidNpadButton_Plus)  // + again: "Exit KaiJisho?", as the other Kai apps.
        appMenuChoose(app, MENU_EXIT);
}

static void exitButtons(App *app, uint64_t pressed)
{
    app->menu_cursor = moved(app->menu_cursor, pressed, 2);
    if ((pressed & HidNpadButton_Plus) || ((pressed & HidNpadButton_A) && app->menu_cursor == 0))
        app->quit = true;
    else if (pressed & (HidNpadButton_A | HidNpadButton_B))
        app->panel = PANEL_NONE;
}

static void confirmButtons(App *app, uint64_t pressed)
{
    app->confirm_cursor = moved(app->confirm_cursor, pressed, 2);
    if (pressed & HidNpadButton_A)
        appConfirmChoose(app);
    else if (pressed & HidNpadButton_B)
        app->panel = PANEL_NONE;
}

static void settingsButtons(App *app, uint64_t pressed)
{
    PanelRow rows[PANEL_ROWS_MAX];
    int count = appSettingsRows(app, rows);
    app->settings_cursor = moved(app->settings_cursor, pressed, count);
    int dir = pressed & BUTTONS_LEFT ? -1 : pressed & BUTTONS_RIGHT ? 1 : 0;
    if ((pressed & HidNpadButton_B) && app->settings_page == SET_DATA && appDataDownloading(NULL, NULL))
        appDataCancel(app);  // B stops the download first, as on the screen without a dictionary.
    else if (pressed & HidNpadButton_B)
        appSettingsBack(app);
    else if (count && ((pressed & HidNpadButton_A) || (dir && rows[app->settings_cursor].kind == ROW_STEP)))
        appSettingsActivate(app, app->settings_cursor, dir);
}

static void pickButtons(App *app, uint64_t pressed)
{
    app->pick_cursor = moved(app->pick_cursor, pressed, languagesCount());
    if (pressed & HidNpadButton_A)
        appPickChoose(app, app->pick_cursor);
    else if (pressed & HidNpadButton_B)
        app->panel = PANEL_SETTINGS;
}

void appPanelButtons(App *app, uint64_t pressed)
{
    switch (app->panel) {
        case PANEL_MENU: menuButtons(app, pressed); break;
        case PANEL_EXIT: exitButtons(app, pressed); break;
        case PANEL_CONFIRM: confirmButtons(app, pressed); break;
        case PANEL_SETTINGS: settingsButtons(app, pressed); break;
        case PANEL_PICK: pickButtons(app, pressed); break;
        case PANEL_NONE: break;
    }
}
