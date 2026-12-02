// KaiJisho's state and what the buttons and the touch screen do with it. The screens (ui*.c) only draw
// it. Nothing here waits for the databases: the worker's thread answers, and appUpdate takes the answers.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "datarelease.h"
#include "kd_files.h"
#include "kd_worker.h"
#include "kinetic.h"
#include "notice.h"
#include "prefs.h"
#include "sysinfo.h"
#include "touch.h"
#include "wordlist.h"

#define APP_FOLDER_MAX 512
#define FOOTER_H 56
#define ROW_H 74               // A word of a list.
#define SEARCH_TOP 146         // The results' first row.
#define LIST_TOP 78            // Favorites' and History's.
#define PAGE_TOP 72            // A word's or a kanji's page, under its bar.
#define NAV_MAX 24
#define LINKS_MAX 48
#define PANEL_ROWS_MAX 8
#define PICK_MAX 32
#define FAVORITES_MAX 5000
#define HISTORY_MAX 300
#define GRID_COLUMNS 9         // Of the components,
#define GRID_CELL 54
#define FOUND_COLUMNS 8        // and of the kanji found.
#define FOUND_CELL 76
#define GRID_TOP 124
#define PAPER_X 32             // What's written on, in the Kanji tab.
#define PAPER_Y GRID_TOP
#define PAPER_SIZE 500
#define KANJI_WORDS_TOP 356    // The words of a kanji's page.

typedef enum { VIEW_HOME, VIEW_WORD, VIEW_KANJI } View;
typedef enum { TAB_SEARCH, TAB_KANJI, TAB_FAVORITES, TAB_HISTORY, TAB_COUNT } HomeTab;
typedef enum { PANEL_NONE, PANEL_MENU, PANEL_EXIT, PANEL_CONFIRM, PANEL_SETTINGS, PANEL_PICK } Panel;
typedef enum { SET_MAIN, SET_SEARCH, SET_DISPLAY, SET_DATA, SET_ABOUT, SET_SOURCES, SET_CREDITS } SettingsPage;

typedef enum {
    MENU_SEARCH,
    MENU_RETRY,
    MENU_CLEAR_HISTORY,
    MENU_CLEAR_FAVORITES,
    MENU_SORT_FAVORITES,
    MENU_EXPORT_FAVORITES,
    MENU_EXPORT_DECK,
    MENU_SETTINGS,
    MENU_EXIT,
    MENU_COUNT,
} MenuItem;

typedef enum { CONFIRM_HISTORY, CONFIRM_FAVORITES } Confirm;

// A list that scrolls: the chosen row, and how far it is from its top in pixels.
typedef struct {
    int cursor, scroll;
} List;

// Where a page was opened, to come back.
typedef struct {
    View view;
    int id;      // An entry or a kanji.
    int scroll, link;
} Place;

typedef enum { LINK_KANJI, LINK_WORD } LinkKind;

// What can be opened from a word's page: its kanji, and the words it refers to.
typedef struct {
    LinkKind kind;
    uint32_t cp;
    char text[96];
} Link;

typedef enum { PANE_COMPONENTS, PANE_FOUND } Pane;

typedef enum { ROW_OPEN, ROW_STEP, ROW_PICK, ROW_INFO, ROW_ACTION } RowKind;  // ACTION: A does it, no page.

typedef struct {
    int id;
    RowKind kind;
    const char *label, *help;  // In English, for T().
    char value[128];
    bool value_is_name;        // For T() too.
} PanelRow;

typedef struct App {
    char folder[APP_FOLDER_MAX];       // config.
    char data_folder[APP_FOLDER_MAX];  // The databases.
    Prefs prefs;
    SysInfo sys;
    Notices notices;
    TouchTracker touch;
    Kinetic kinetic;
    uint64_t now_ns;
    bool quit;

    KdWorker *worker;
    bool opened;  // The databases were tried.
    KdDbStatus status[KD_PACKAGES];
    char files[KD_PACKAGES][KD_FILE_NAME_MAX];

    View view;
    HomeTab tab;
    Panel panel;

    KdAsk ask;
    char query[KD_QUERY_MAX];
    uint32_t search_ticket;
    bool searching, search_is_first;  // first: of a text just typed (an empty answer tries the other way).
    KdResults *results;
    KdResults *names_only;  // Romaji that found only names: shown if the other way finds nothing either.
    List search_list;

    Place nav[NAV_MAX];  // The pages opened one from another; the last is the one shown.
    int nav_count;
    HomeTab source;      // The list the first page was opened from, for L and R.
    uint32_t detail_ticket, kanji_ticket;
    KdDetail *detail;
    int page_height;     // Of the page's text, when it was last drawn.
    int kanji_words_top; // Of the kanji's page, when it was last drawn (0: KANJI_WORDS_TOP).
    Link links[LINKS_MAX];
    int link_count;
    KdKanjiPage *kanji;
    uint64_t strokes_start_ns;

    bool index_asked;
    KdKanjiIndex *index;
    bool chosen[KD_COMPONENTS_MAX], possible[KD_COMPONENTS_MAX];
    int chosen_count;
    char reading[64];    // The reading looked for; empty: by components.
    uint32_t reading_ticket;
    uint32_t found[KD_KANJI_HITS_MAX];
    int found_count;
    Pane pane;           // PANE_COMPONENTS: the paper, while drawing.
    bool drawing;        // Writing the kanji, not choosing components.
    KdInk ink;           // In the paper's pixels.
    bool pen_down, pen_armed, touch_drawing, hand_waiting;
    float pen_x, pen_y;
    uint64_t pen_ns;
    uint32_t hand_ticket;
    List grid, found_list;  // The cursor is a cell.

    WordList favorites, history;
    List favorites_list, history_list;
    int *order;  // The favorites' order on screen.
    int order_count;

    int menu_cursor;
    Confirm confirm;
    int confirm_cursor;
    SettingsPage settings_page;
    int settings_cursor;
    int pick_cursor;
    unsigned update_seen;  // The update status last said.
    bool update_manual;    // Asked from Settings: "up to date" and failures are said.
    unsigned data_seen;    // The download's status last said (datafetch.h).
    bool data_manual;      // A look for new data asked: what it found is said.
    bool data_told;        // Newer data found by the daily look was said.
    DataRelease data_release;  // The latest release's dictionary files, once read.
    bool data_known;
    uint32_t deck_ticket;  // The .apkg being written by the worker (app_deck.c), 0 for none.
    int deck_count;
    char deck_path[APP_FOLDER_MAX + 48];
} App;

// app.c
void appInit(App *app, const char *folder);
void appFree(App *app);
void appUpdate(App *app, uint64_t now_ns);
void appHandleButtons(App *app, uint64_t pressed, uint64_t now_ns);
// pressed with the right stick's directions as the d-pad's, where the screen gives them no job of its own.
uint64_t appRightStickAsDpad(const App *app, uint64_t pressed);
void appHandleTouch(App *app, bool touching, int x, int y, uint64_t now_ns);
void appNotice(App *app, NoticeKind kind, const char *text);
// Finds the databases again and opens them.
void appOpenData(App *app);
int appListBottom(void);  // Where lists and pages end: the help line.

// app_lists.c: the lists of words.
typedef struct {
    int entry;
    const char *head, *reading, *gloss;
    const KdHit *hit;  // Of a search.
    int64_t when;      // Of the history.
    int jlpt;          // Of a search: the estimated level, 0 for none.
    const char *kinds;  // A proper name's kinds' codes (hit->match KD_MATCH_NAME), NULL for a word.
} ListWord;

// Whether a row is a proper name (a search's, after the words): no page nor star of its own.
static inline bool appIsName(const ListWord *word)
{
    return word->kinds != NULL;
}

int appListCount(const App *app, HomeTab tab);
bool appListWord(const App *app, HomeTab tab, int index, ListWord *out);
List *appList(App *app, HomeTab tab);
int appListTop(HomeTab tab);
int appListVisible(HomeTab tab);  // Pixels.
int appRowH(const App *app);       // A word of a list: ROW_H at the text size of Settings.
// Where the words of a kanji's page begin: under what is said of the kanji, as tall as the text size makes it.
int appKanjiWordsTop(const App *app);
void appListMove(App *app, HomeTab tab, int by);
void appListScroll(App *app, HomeTab tab, int by);
void appOpenRow(App *app, HomeTab tab, int index);
bool appIsFavorite(const App *app, int entry);
void appToggleFavorite(App *app, const ListWord *word);
void appAddHistory(App *app, const ListWord *word);
// A proper name's row: its kinds in the app's language, then what it is (gloss), into out.
void appNameLine(const ListWord *word, char *out, size_t size);
void appSayName(App *app, const ListWord *word);
void appSortFavorites(App *app);
void appSaveList(App *app, const WordList *list);
// Writes the favorites, in their order on screen, as a file for Anki next to the config folder, and says where.
void appExportFavorites(App *app);
// The favorites as a deck for KaiCards and Anki (.apkg), written by the worker; appDeckTick says when it's done.
void appExportDeck(App *app);
void appDeckTick(App *app);

// app_search.c
void appStartSearch(App *app, const char *query, KdAsk ask);
void appTypeSearch(App *app);
void appSetAsk(App *app, KdAsk ask);
void appTakeResults(App *app);

// app_page.c: a word's and a kanji's pages.
void appOpenWord(App *app, int entry);
void appOpenKanji(App *app, uint32_t cp);
void appBack(App *app);
void appTakePages(App *app);
void appPageButtons(App *app, uint64_t pressed);
void appPageScroll(App *app, int by);
void appOpenLink(App *app, int link);
void appStep(App *app, int by);  // The next or previous word of the list it was opened from.
void appPageFavorite(App *app);
void appReplayStrokes(App *app);
// Asks again for the word shown (its examples are in the language in use).
void appPageReload(App *app);

// app_kanji.c: the Kanji tab.
void appKanjiEnter(App *app);
void appKanjiTake(App *app);
void appKanjiButtons(App *app, uint64_t pressed);
void appKanjiToggle(App *app, int component);
void appKanjiClear(App *app);
void appKanjiType(App *app);
void appKanjiScroll(App *app, Pane pane, int by);

// What a list of kanji found has; sorted: the commonest first.
void appKanjiSetFound(App *app, const uint32_t *found, int count, bool sorted);

// app_draw.c: writing in the Kanji tab.
void appDrawEnter(App *app, bool drawing);
void appDrawUndo(App *app);
void appDrawClear(App *app);
// A finger at x, y; whether it's writing (and nothing else).
bool appDrawTouch(App *app, bool touching, int x, int y);
// Each frame: whether A is held, and the left stick (-1 to 1, y down).
void appDrawPen(App *app, bool held, float stick_x, float stick_y, uint64_t now_ns);
void appDrawTake(App *app);
void appDrawOpen(App *app, int index, bool search);
bool appDrawButtons(App *app, uint64_t pressed);

// app_panels.c: the + menu, Settings and their questions.
int appMenuRows(const App *app, MenuItem *out);
void appOpenMenu(App *app);
void appMenuChoose(App *app, MenuItem item);
void appConfirmChoose(App *app);
int appSettingsRows(App *app, PanelRow *rows);
const char *appSettingsTitle(const App *app);
void appSettingsActivate(App *app, int index, int dir);
void appSettingsBack(App *app);
void appPickChoose(App *app, int index);
void appPanelButtons(App *app, uint64_t pressed);
void appSaveSettings(App *app);
const char *appStatusText(const App *app, KdPackage package);

// app_update.c: the daily look for a new version (updatefetch.h), and what it found said.
void appStartUpdates(App *app, const char *nro_path);
void appStopUpdates(void);
void appUpdatesTick(App *app);
void appUpdatesActivate(App *app);
void appUpdatesValue(const App *app, char *out, size_t size);

// app_data.c: downloading the dictionary (datafetch.h), and putting it in place with the databases closed.
void appDataStart(App *app);
void appDataStop(void);
void appDataTick(App *app);
// What the daily look for a new version read of the release's dictionary files.
void appDataOffer(App *app, const DataRelease *release);
void appDataLook(App *app);
void appDataDownload(App *app);
void appDataGetNames(App *app);  // The optional proper names (JMnedict).
bool appHasNames(const App *app);
void appDataNamesValue(const App *app, char *out, size_t size);  // Or cancels the download under way.
void appDataCancel(App *app);
bool appDataBusy(void);           // Looking or downloading.
bool appDataDownloading(int64_t *done, int64_t *total);
// The rows of Settings > Data, and the no-data screen's button ("Download the dictionary (40 MB)").
void appDataLookValue(const App *app, char *out, size_t size);
void appDataDownloadValue(const App *app, char *out, size_t size);
void appDataButton(const App *app, char *out, size_t size);
