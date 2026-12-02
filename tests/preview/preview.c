// Renders KaiJisho's screens with the real databases, driven by the same button and touch code as on the
// console, in the nine languages, and checks that every touch target answers. Problems make it fail.
//   preview SHOTS DATA        from tests/preview/build
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "app.h"
#include "buttons.h"
#include "font.h"
#include "gfx.h"
#include "lang.h"
#include "languages.h"
#include "ui.h"
#include "ui_common.h"
#include "ui_hit.h"

#include "updatefetch.h"
#include "preview.h"

#define HOME_FOLDER "home/kaijisho"
#define CONFIG HOME_FOLDER "/config"
#define WAIT_TURNS 4000

extern const char *g_preview_typed;
extern UpdateStatus g_preview_update;
extern bool g_preview_install_asked;

static uint32_t g_pixels[GFX_FB_WIDTH * GFX_FB_HEIGHT];
static int g_problems, g_targets, g_checks, g_arrows;
static const char *g_dir;
const char *g_prefix = "";
uint64_t g_now = 1000000000ull;

void problem(const char *what, const char *where)
{
    printf("PREVIEW: %s%s: %s\n", g_prefix, where, what);
    g_problems++;
}

void expect(bool good, const char *what)
{
    g_checks++;
    if (!good)
        problem(what, "");
}

static void writePpm(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) {
        problem("can't be written", path);
        return;
    }
    int w = gfxFbWidth(), h = gfxFbHeight();
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; i++) {
        uint32_t p = g_pixels[i];
        unsigned char rgb[3] = {p & 0xFF, (p >> 8) & 0xFF, (p >> 16) & 0xFF};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

void draw(App *app)
{
    gfxSetTarget(g_pixels, (uint32_t)gfxFbWidth());
    uiDraw(app, g_now);
    gfxSetTarget(NULL, 0);
}

static bool isBackground(const HitRegion *r)
{
    return r->kind == HIT_LIST || r->kind == HIT_OVERLAY_OUT || r->kind == HIT_GRID ||
           ((r->kind == HIT_MENU_ITEM || r->kind == HIT_ROW || r->kind == HIT_PICK) && r->arg < 0);
}

// What a target does must be something its screen answers to: see tapHome, tapPage and tapPanel.
static bool isAnswered(const App *app, const HitRegion *r)
{
    static const HitKind HOME[] = {HIT_EXIT, HIT_MENU_BUTTON, HIT_TAB, HIT_SEARCH, HIT_ASK, HIT_ROW_WORD, HIT_ROW_STAR,
                                   HIT_ROW_REMOVE, HIT_COMPONENT, HIT_FOUND, HIT_KANJI_TYPE, HIT_KANJI_CLEAR, HIT_RETRY,
                                   HIT_DRAW, HIT_DRAW_UNDO, HIT_DRAW_CLEAR, HIT_DATA_DOWNLOAD, HIT_DATA_CANCEL};
    static const HitKind PAGE[] = {HIT_BACK, HIT_FAVORITE, HIT_STEP, HIT_LINK, HIT_STROKES, HIT_SEARCH, HIT_ROW_WORD};
    static const HitKind PANEL_KINDS[] = {HIT_MENU_ITEM, HIT_EXIT_ITEM, HIT_CONFIRM_ITEM, HIT_ROW, HIT_ROW_STEP,
                                          HIT_PANEL_BACK, HIT_PICK};
    const HitKind *kinds = app->panel != PANEL_NONE ? PANEL_KINDS : app->view == VIEW_HOME ? HOME : PAGE;
    size_t count = app->panel != PANEL_NONE ? sizeof(PANEL_KINDS) / sizeof(HitKind)
                   : app->view == VIEW_HOME ? sizeof(HOME) / sizeof(HitKind)
                                            : sizeof(PAGE) / sizeof(HitKind);
    for (size_t i = 0; i < count; i++)
        if (kinds[i] == r->kind)
            return true;
    return r->kind == HIT_NOTICE;
}

static int firstTarget(void)
{
    int first = 0;
    for (int i = 0; i < uiHitCount(); i++)
        if (uiHitAt(i)->kind == HIT_OVERLAY_OUT)
            first = i;
    return first;
}

// Every target's middle must find that target (not one drawn over it), on the screen, and be answered.
static void checkTouch(const App *app, const char *name)
{
    char what[160];
    if (uiHitCount() >= HIT_MAX_REGIONS)
        problem("too many targets", name);
    for (int i = firstTarget(); i < uiHitCount(); i++) {
        const HitRegion *r = uiHitAt(i);
        if (isBackground(r))
            continue;
        g_targets++;
        snprintf(what, sizeof(what), "target of kind %d arg %d at %d,%d %dx%d", r->kind, r->arg, r->x, r->y, r->w, r->h);
        if (r->x < -8 || r->y < 0 || r->x + r->w > gfxLayoutWidth() + 8 || r->y + r->h > gfxLayoutHeight() + 1)
            problem("off the screen", what);
        if (!isAnswered(app, r))
            problem("not answered", what);
        if (r->kind == HIT_ROW_WORD)  // Its stars are over its end: its beginning must answer.
            continue;
        const HitRegion *found = uiHitFind(r->x + r->w / 2, r->y + r->h / 2);
        if (found && found->kind == HIT_NOTICE)
            continue;
        if (found != r && !(found && found->kind == r->kind && found->arg == r->arg))
            problem("covered by another", what);
    }
}

static const HitRegion *stepTarget(int arg)
{
    for (int i = uiHitCount() - 1; i >= 0; i--)
        if (uiHitAt(i)->kind == HIT_ROW_STEP && uiHitAt(i)->arg == arg)
            return uiHitAt(i);
    return NULL;
}

// A stepped row's arrows are drawn at both sides of its value: a tap on each must step that way.
static void checkArrows(App *app, const char *name)
{
    PanelRow rows[PANEL_ROWS_MAX];
    int n = app->panel == PANEL_SETTINGS ? appSettingsRows(app, rows) : 0;
    for (int i = 0; i < n; i++) {
        if (rows[i].kind != ROW_STEP)
            continue;
        const HitRegion *plus = stepTarget(i * 2 + 1), *less = NULL, *more = NULL;
        if (plus) {
            int right = plus->x + plus->w - 20, y = plus->y + plus->h / 2;
            const char *shown = rows[i].value_is_name ? T(rows[i].value) : rows[i].value;
            less = uiHitFind(right - 37 - fontTextWidth(FONT_BOLD, 20, shown), y);
            more = uiHitFind(right - 5, y);
        }
        g_arrows += 2;
        if (!less || less->kind != HIT_ROW_STEP || less->arg != i * 2)
            problem("its left arrow doesn't step back", rows[i].label);
        if (!more || more->kind != HIT_ROW_STEP || more->arg != i * 2 + 1)
            problem("its right arrow doesn't step forward", rows[i].label);
    }
    (void)name;
}

void shot(App *app, const char *name)
{
    app->notices = (Notices){0};
    shotKeep(app, name);
}

void shotKeep(App *app, const char *name)
{
    char path[512];
    uiTextsCut();
    draw(app);
    if (uiTextsCut())
        problem("a text is cut: it doesn't fit", name);
    checkTouch(app, name);
    checkArrows(app, name);
    snprintf(path, sizeof(path), "%s/%s%s.ppm", g_dir, g_prefix, name);
    writePpm(path);
}

void turn(App *app)
{
    struct timespec ts = {0, 1000000};
    nanosleep(&ts, NULL);
    g_now += 16000000ull;
    appUpdate(app, g_now);
}

void settle(App *app)
{
    for (int i = 0; i < WAIT_TURNS; i++) {
        turn(app);
        bool waiting = !app->opened || app->searching || (app->view == VIEW_WORD && !app->detail) ||
                       (app->view == VIEW_KANJI && !app->kanji) ||
                       (app->tab == TAB_KANJI && app->opened && app->status[0] == KD_DB_OK && !app->index);
        if (!waiting)
            return;
    }
    problem("never answered", "the worker");
}

void press(App *app, uint64_t buttons)
{
    g_now += 300000000ull;
    appHandleButtons(app, buttons, g_now);
    settle(app);
    draw(app);
}

static void touchAt(App *app, int x, int y, uint64_t length)
{
    g_now += 16000000ull;
    appHandleTouch(app, true, x, y, g_now);
    g_now += length;
    appHandleTouch(app, true, x, y, g_now);
    g_now += 16000000ull;
    appHandleTouch(app, false, x, y, g_now);
    settle(app);
    draw(app);
}

// A tap on the topmost target of kind (and arg, unless it's -2), near its left end.
bool tap(App *app, HitKind kind, int arg)
{
    app->notices = (Notices){0};
    draw(app);
    for (int i = uiHitCount() - 1; i >= 0; i--) {
        const HitRegion *r = uiHitAt(i);
        if (r->kind != kind || (arg != -2 && r->arg != arg))
            continue;
        touchAt(app, r->x + (r->w > 60 ? 30 : r->w / 2), r->y + r->h / 2, 80000000ull);
        return true;
    }
    char what[64];
    snprintf(what, sizeof(what), "kind %d arg %d", kind, arg);
    problem("no target to tap", what);
    return false;
}

static void drag(App *app, int x, int y, int by)
{
    g_now += 16000000ull;
    appHandleTouch(app, true, x, y, g_now);
    for (int i = 1; i <= 8; i++) {
        g_now += 16000000ull;
        appHandleTouch(app, true, x, y + by * i / 8, g_now);
    }
    g_now += 200000000ull;  // Held still: no glide.
    appHandleTouch(app, true, x, y + by, g_now);
    appHandleTouch(app, false, x, y + by, g_now);
    settle(app);
}

void type(App *app, const char *text)
{
    g_preview_typed = text;
    press(app, HidNpadButton_Y);
}

static bool firstIs(App *app, const char *head)
{
    ListWord word;
    return appListWord(app, TAB_SEARCH, 0, &word) && strcmp(word.head, head) == 0;
}

static void searchScreens(App *app)
{
    shot(app, "01-start");
    type(app, "食べさせられた");
    expect(firstIs(app, "食べる"), "a conjugated word is found");
    shot(app, "02-conjugated");
    type(app, "taberu");
    expect(app->ask == KD_ASK_JAPANESE && firstIs(app, "食べる"), "romaji is found");
    type(app, "street");
    expect(app->ask == KD_ASK_ENGLISH && app->results && app->results->count, "letters that aren't romaji look for a meaning");
    type(app, "house");
    press(app, HidNpadButton_R);
    expect(app->ask == KD_ASK_ENGLISH, "R looks for a meaning");
    shot(app, "03-english");
    press(app, HidNpadButton_L);
    expect(app->ask == KD_ASK_JAPANESE, "L goes back to Japanese");
    tap(app, HIT_ASK, KD_ASK_ENGLISH);
    expect(app->ask == KD_ASK_ENGLISH, "a tap looks for a meaning");
    press(app, HidNpadButton_R);
    expect(app->ask == KD_ASK_ENGLISH, "and there's nothing past English: meanings are English only");
    type(app, "zzzqqq");
    shot(app, "05-nothing");
    type(app, "か");
    press(app, HidNpadButton_Down);
    press(app, HidNpadButton_Down);
    expect(app->search_list.cursor == 2, "down moves the cursor");
    for (int i = 0; i < 5; i++)
        press(app, HidNpadButton_Right);
    expect(app->search_list.cursor == 32 && app->search_list.scroll > 0, "right goes down a page");
    shot(app, "06-long-list");
    int scroll = app->search_list.scroll;
    drag(app, 400, 400, 150);
    expect(app->search_list.scroll < scroll, "a drag scrolls the list");
    press(app, HidNpadButton_X);
    ListWord word;
    expect(appListWord(app, TAB_SEARCH, app->search_list.cursor, &word) && appIsFavorite(app, word.entry), "X adds a favorite");
    draw(app);
    press(app, HidNpadButton_X);
    expect(!appIsFavorite(app, word.entry), "X again takes it off");
}

static void wordScreens(App *app)
{
    type(app, "食べる");
    tap(app, HIT_ROW_WORD, 0);
    expect(app->view == VIEW_WORD && app->detail && app->detail->found, "a tap opens the word");
    shot(app, "10-word");
    tap(app, HIT_FAVORITE, -2);
    expect(appIsFavorite(app, app->detail->entry.id), "the star adds a favorite");
    shot(app, "11-word-favorite");
    tap(app, HIT_LINK, 0);
    expect(app->view == VIEW_KANJI && app->kanji && app->kanji->found, "a tap on a kanji opens it");
    g_now += 4000000000ull;
    shot(app, "12-kanji-strokes");
    g_now += 20000000000ull;
    shot(app, "13-kanji");
    press(app, HidNpadButton_X);
    expect(app->strokes_start_ns > g_now - 1000000000ull, "X draws the strokes again");
    press(app, HidNpadButton_Down);
    press(app, HidNpadButton_A);
    expect(app->view == VIEW_WORD && app->nav_count == 3, "A opens a word of the kanji");
    press(app, HidNpadButton_B);
    expect(app->view == VIEW_KANJI && app->nav[1].link == 1, "B goes back to the kanji, on that word");
    tap(app, HIT_BACK, -2);
    tap(app, HIT_BACK, -2);
    expect(app->view == VIEW_HOME && app->nav_count == 0, "Back by touch to the list");
    press(app, HidNpadButton_A);
    press(app, HidNpadButton_R);
    expect(app->search_list.cursor == 1, "R opens the next word");
    tap(app, HIT_STEP, -1);
    expect(app->search_list.cursor == 0, "the arrow opens the one before");
    press(app, HidNpadButton_B);
}

static void longWordScreens(App *app)
{
    static const char *const WORDS[] = {"掛ける", "人", "コーヒー", "彼処", "上", "今日は"};
    for (size_t i = 0; i < sizeof(WORDS) / sizeof(WORDS[0]); i++) {
        char name[32];
        type(app, WORDS[i]);
        press(app, HidNpadButton_A);
        expect(app->detail && app->detail->found, "the word opens");
        snprintf(name, sizeof(name), "14-word-%d", (int)i);
        shot(app, name);
        press(app, HidNpadButton_Right);
        press(app, HidNpadButton_Down);
        for (int d = 0; d < 400; d++)
            appPageScroll(app, 60);
        snprintf(name, sizeof(name), "15-word-%d-end", (int)i);
        shot(app, name);
        expect(app->page_height <= 628 || app->nav[0].scroll > 0, "down scrolls a long word");
        drag(app, 900, 300, 200);
        press(app, HidNpadButton_B);
    }
    type(app, "上げる");
    press(app, HidNpadButton_A);
    int see = -1;
    for (int i = 0; i < app->link_count && see < 0; i++)
        see = app->links[i].kind == LINK_WORD ? i : -1;
    if (see >= 0) {
        char text[96];
        memcpy(text, app->links[see].text, sizeof(text));
        app->nav[0].link = see;
        press(app, HidNpadButton_A);
        expect(app->view == VIEW_HOME && strcmp(app->query, text) == 0, "a word referred to is looked for");
    }
}

static void kanjiScreens(App *app)
{
    app->view = VIEW_HOME;
    app->tab = TAB_SEARCH;
    press(app, HidNpadButton_ZR);
    expect(app->tab == TAB_KANJI && app->index && app->index->components.count == 253, "ZR opens Kanji");
    shot(app, "20-kanji-tab");
    press(app, HidNpadButton_A);
    expect(app->chosen_count == 1 && app->found_count > 0, "A chooses a component");
    press(app, HidNpadButton_A);
    expect(app->chosen_count == 0 && app->found_count == 0, "A again takes it off");
    for (int i = 0; i < 12; i++)
        press(app, HidNpadButton_Down);
    expect(app->grid.scroll > 0, "down scrolls the components");
    shot(app, "21-kanji-scrolled");
    tap(app, HIT_COMPONENT, 100);
    expect(app->chosen[100] && app->found_count > 0, "a tap chooses a component");
    shot(app, "22-kanji-found");
    press(app, HidNpadButton_R);
    expect(app->pane == PANE_FOUND, "R goes to the kanji found");
    press(app, HidNpadButton_Right);
    press(app, HidNpadButton_A);
    expect(app->view == VIEW_KANJI && app->kanji && app->kanji->kanji.cp == app->found[1], "A opens the kanji");
    press(app, HidNpadButton_B);
    tap(app, HIT_FOUND, 0);
    expect(app->view == VIEW_KANJI, "a tap opens a kanji");
    tap(app, HIT_STROKES, -2);
    tap(app, HIT_BACK, -2);
    press(app, HidNpadButton_L);
    expect(app->pane == PANE_COMPONENTS, "L goes to the components");
    tap(app, HIT_KANJI_CLEAR, -2);
    expect(app->chosen_count == 0, "Clear by touch");
    g_preview_typed = "shoku";
    press(app, HidNpadButton_Y);
    for (int i = 0; i < 500 && !app->found_count; i++)
        turn(app);
    expect(app->found_count > 5 && app->pane == PANE_FOUND, "kanji by a reading");
    shot(app, "23-kanji-reading");
    drag(app, 800, 400, -120);
    press(app, HidNpadButton_X);
    expect(!app->reading[0] && app->found_count == 0, "X clears");
    g_preview_typed = "ああああ";
    tap(app, HIT_KANJI_TYPE, -2);
    press(app, HidNpadButton_B);
    // Rare kanji, and one that KanjiVG doesn't have.
    static const uint32_t ODD[] = {0x9F98, 0x9B31, 0x20B9F};
    for (size_t i = 0; i < 3; i++) {
        char name[32];
        app->nav_count = 0;
        appOpenKanji(app, ODD[i]);
        settle(app);
        g_now += 40000000000ull;
        snprintf(name, sizeof(name), "24-kanji-odd-%d", (int)i);
        shot(app, name);
        press(app, HidNpadButton_B);
    }
}

static void finger(App *app, int x0, int y0, int x1, int y1)
{
    for (int i = 0; i <= 20; i++) {
        g_now += 16000000ull;
        appHandleTouch(app, true, x0 + (x1 - x0) * i / 20, y0 + (y1 - y0) * i / 20, g_now);
    }
    g_now += 16000000ull;
    appHandleTouch(app, false, x1, y1, g_now);
}

static void waitHand(App *app)
{
    for (int i = 0; i < WAIT_TURNS && app->hand_waiting; i++)
        turn(app);
    expect(!app->hand_waiting, "what's written is recognized");
}

static void drawScreens(App *app)
{
    tap(app, HIT_TAB, TAB_KANJI);
    appKanjiClear(app);
    press(app, HidNpadButton_Minus);
    expect(app->drawing && app->ink.count == 0, "- opens the paper");
    shot(app, "25-write-empty");
    finger(app, 100, 350, 460, 345);
    finger(app, 280, 170, 283, 590);
    waitHand(app);
    expect(app->ink.count == 2 && app->found_count > 5 && app->found[0] == 0x5341, "a finger writes 十");
    shot(app, "26-write-ten");
    finger(app, 200, 600, 360, 598);
    waitHand(app);
    expect(app->found[0] == 0x571F || app->found[0] == 0x58EB, "one stroke more is 土 or 士");
    press(app, HidNpadButton_X);
    waitHand(app);
    expect(app->ink.count == 2 && app->found[0] == 0x5341, "X takes the last stroke off");
    tap(app, HIT_DRAW_UNDO, -2);
    waitHand(app);
    expect(app->ink.count == 1, "Undo by touch");
    tap(app, HIT_DRAW_CLEAR, -2);
    expect(app->ink.count == 0 && app->found_count == 0, "Clear by touch");
    appDrawPen(app, false, 0, 0, g_now);
    for (int i = 0; i < 60; i++) {  // The stick: to the left, then A held to the right.
        g_now += 16000000ull;
        appDrawPen(app, i > 25, i < 25 ? -1.0f : 1.0f, 0, g_now);
    }
    expect(app->pen_down && app->ink.count == 1, "the stick writes while A is held");
    shot(app, "27-write-stick");
    g_now += 16000000ull;
    appDrawPen(app, false, 0, 0, g_now);
    waitHand(app);
    expect(app->found_count > 0 && (app->found[0] == 0x4E00 || app->found[0] == 0x30FC), "and it's 一 or ー");
    press(app, HidNpadButton_R);
    expect(app->pane == PANE_FOUND, "R goes to what's found");
    press(app, HidNpadButton_X);
    expect(app->view == VIEW_HOME && app->tab == TAB_SEARCH && app->query[0], "X looks for words with it");
    tap(app, HIT_TAB, TAB_KANJI);
    expect(app->drawing && app->ink.count == 1, "what's written stays");
    finger(app, 280, 170, 283, 590);
    waitHand(app);
    tap(app, HIT_FOUND, 0);
    expect(app->view != VIEW_HOME || app->query[0], "a tap opens one found");
    press(app, HidNpadButton_B);
    tap(app, HIT_TAB, TAB_KANJI);
    tap(app, HIT_DRAW, -2);
    expect(!app->drawing && app->found_count == 0, "back to the components by touch");
    tap(app, HIT_DRAW, -2);
    press(app, HidNpadButton_B);
    expect(!app->drawing, "B leaves the paper");
}

static void listScreens(App *app)
{
    tap(app, HIT_TAB, TAB_FAVORITES);
    expect(app->tab == TAB_FAVORITES && app->order_count == app->favorites.count, "a tap opens Favorites");
    int count = app->favorites.count;
    shot(app, "30-favorites");
    press(app, HidNpadButton_Minus);
    expect(app->prefs.favorites_by_reading, "- changes the order");
    press(app, HidNpadButton_Plus);
    shot(app, "31-favorites-menu");
    deckScreens(app);
    press(app, HidNpadButton_B);
    tap(app, HIT_ROW_STAR, 0);
    expect(app->favorites.count == count - 1, "its star takes a favorite off");
    tap(app, HIT_TAB, TAB_HISTORY);
    expect(app->history.count > 3, "the history has the words opened");
    shot(app, "32-history");
    count = app->history.count;
    press(app, HidNpadButton_A);
    expect(app->view == VIEW_WORD, "A opens a word of the history");
    press(app, HidNpadButton_R);
    expect(app->history_list.cursor == 1, "R goes to the next of the history");
    press(app, HidNpadButton_B);
    expect(app->history.count == count, "walking the history doesn't change it");
    press(app, HidNpadButton_X);
    expect(app->history.count == count - 1, "X removes one");
    tap(app, HIT_ROW_REMOVE, 0);
    expect(app->history.count == count - 2, "its x removes one");
    for (int i = uiHitCount() - 1; i >= 0; i--)
        if (uiHitAt(i)->kind == HIT_ROW_WORD && uiHitAt(i)->arg == 0) {
            int before = app->favorites.count;
            touchAt(app, uiHitAt(i)->x + 40, uiHitAt(i)->y + 20, 700000000ull);
            expect(app->favorites.count != before, "holding a word changes its star");
            break;
        }
    press(app, HidNpadButton_Plus);
    MenuItem rows[MENU_COUNT];
    int n = appMenuRows(app, rows);
    for (int i = 0; i < n; i++)
        if (rows[i] == MENU_CLEAR_HISTORY)
            tap(app, HIT_MENU_ITEM, i);
    expect(app->panel == PANEL_CONFIRM, "clearing asks first");
    shot(app, "33-confirm");
    press(app, HidNpadButton_A);
    expect(app->history.count > 0, "Cancel is the first choice");
    appMenuChoose(app, MENU_CLEAR_HISTORY);
    tap(app, HIT_CONFIRM_ITEM, 0);
    expect(app->history.count == 0, "the history is cleared");
    shot(app, "34-history-empty");
}

// Settings > About, on its update rows: what the check found, by where KaiJisho runs from, and what A does.
static void updateScreens(App *app)
{
    expect(app->settings_page == SET_ABOUT, "About is open");
    app->settings_cursor = 2;
    bool on = app->prefs.update_check;
    press(app, HidNpadButton_Right);
    expect(app->prefs.update_check != on, "right turns the daily look off or on");
    tap(app, HIT_ROW_STEP, 2 * 2);
    expect(app->prefs.update_check == on, "a tap on its left arrow turns it back");
    g_preview_update = (UpdateStatus){.state = UPDATE_FOUND, .place = UPDATE_PLACE_LOOSE, .tag = "v9.9.9", .serial = 7};
    app->settings_cursor = 3;
    turn(app);
    shot(app, "44-about-found");
    expect(!strcmp(app->prefs.update_tag, "v9.9.9"), "a newer version found is remembered");
    g_preview_install_asked = false;
    tap(app, HIT_ROW, 3);
    expect(g_preview_install_asked, "A, or a tap, on New version installs it from sdmc:/switch");
    g_preview_update = (UpdateStatus){.state = UPDATE_FOUND, .place = UPDATE_PLACE_LOOSE, .tag = "v9.9.9", .serial = 8,
                                      .new_data = true, .data_zip = "kaijisho-data3-20270301.zip"};
    g_preview_install_asked = false;
    shot(app, "44-about-new-data");
    press(app, HidNpadButton_A);
    expect(!g_preview_install_asked && app->notices.count > 0, "one that needs new data isn't installed, and says why");
    g_preview_update = (UpdateStatus){.state = UPDATE_DOWNLOADING, .place = UPDATE_PLACE_LOOSE, .tag = "v9.9.9",
                                      .serial = 9, .progress = 0.42f};
    shot(app, "44-about-downloading");
    g_preview_update = (UpdateStatus){.state = UPDATE_FOUND, .place = UPDATE_PLACE_BREWSTORE, .tag = "v9.9.9",
                                      .serial = 10, .new_data = true};
    shot(app, "44-about-brewstore");
    g_preview_update = (UpdateStatus){.state = UPDATE_IDLE, .serial = 11};
    app->prefs.update_tag[0] = 0;
    turn(app);
}

// The right stick, on every screen: the d-pad's job, or its own where the help line says so (a list's page, a
// page's scroll).
static void rightStick(App *app)
{
    // A list: left and right page as the d-pad does; up and down page too (its own job, "[RS] Page").
    type(app, "か");
    int start = app->search_list.cursor;
    press(app, HidNpadButton_StickRRight);
    int by_stick = app->search_list.cursor;
    app->search_list.cursor = start;
    press(app, HidNpadButton_Right);
    expect(by_stick == app->search_list.cursor && by_stick > start + 1, "right stick right pages a list, as the d-pad");
    press(app, HidNpadButton_StickRLeft);
    expect(app->search_list.cursor == start, "right stick left pages back");
    press(app, HidNpadButton_StickRDown);
    expect(app->search_list.cursor == by_stick, "right stick down pages down (its own job)");
    press(app, HidNpadButton_StickRUp);
    // A word's page: left and right choose a link, as the d-pad; up and down scroll (as the d-pad, faster).
    press(app, HidNpadButton_A);
    expect(app->view == VIEW_WORD, "a word's page");
    int link = app->nav[app->nav_count - 1].link;
    press(app, HidNpadButton_StickRRight);
    expect(app->link_count < 2 || app->nav[app->nav_count - 1].link == link + 1, "right stick right: the next link");
    press(app, HidNpadButton_StickRLeft);
    expect(app->nav[app->nav_count - 1].link == link, "right stick left: the link before");
    // A kanji's page: up and down scroll the page ("[RS] Scroll"), the d-pad moves among its words.
    press(app, HidNpadButton_A);
    if (app->view == VIEW_KANJI) {
        int scroll = app->nav[app->nav_count - 1].scroll;
        press(app, HidNpadButton_StickRDown);
        expect(app->nav[app->nav_count - 1].scroll > scroll && app->nav[app->nav_count - 1].link == 0,
               "right stick down scrolls a kanji's page");
    }
    for (int i = 0; i < 8 && app->view != VIEW_HOME; i++)
        press(app, HidNpadButton_B);
    // The Kanji tab's grid: all four as the d-pad.
    tap(app, HIT_TAB, TAB_KANJI);
    app->grid.cursor = 0;
    press(app, HidNpadButton_StickRRight);
    expect(app->grid.cursor == 1, "right stick right moves in the grid");
    press(app, HidNpadButton_StickRDown);
    expect(app->grid.cursor == 1 + GRID_COLUMNS, "right stick down moves a row down in the grid");
    press(app, HidNpadButton_StickRUp);
    press(app, HidNpadButton_StickRLeft);
    expect(app->grid.cursor == 0, "and back");
    tap(app, HIT_TAB, TAB_SEARCH);
    // The + menu and Settings: as the d-pad.
    press(app, HidNpadButton_Plus);
    press(app, HidNpadButton_StickRDown);
    expect(app->menu_cursor == 1, "right stick down in the + menu");
    press(app, HidNpadButton_StickRUp);
    expect(app->menu_cursor == 0, "right stick up in the + menu");
    press(app, HidNpadButton_B);
    appMenuChoose(app, MENU_SETTINGS);
    press(app, HidNpadButton_StickRDown);
    expect(app->settings_cursor == 1, "right stick down in Settings");
    press(app, HidNpadButton_A);
    expect(app->settings_page == SET_DISPLAY, "Display");
    app->settings_cursor = 1;
    int accent = app->prefs.accent;
    press(app, HidNpadButton_StickRRight);
    expect(app->prefs.accent != accent, "right stick right changes a value");
    press(app, HidNpadButton_StickRLeft);
    expect(app->prefs.accent == accent, "right stick left changes it back");
    press(app, HidNpadButton_B);
    press(app, HidNpadButton_B);
    expect(app->panel == PANEL_NONE, "Settings closed");
}

// Every notice the app can show, with its longest arguments, in the language in use: none may be cut.
static void noticeTexts(App *app)
{
    static const char *const PLAIN[] = {
        N_("The dictionary couldn't be started."), N_("A list of words couldn't be read from the SD card."),
        N_("The example sentences' file is from another version of KaiJisho: they won't be shown."),
        N_("No kanji is read so."), N_("The keyboard couldn't be opened."), N_("The list couldn't be saved on the SD card."),
        N_("The file for Anki couldn't be written on the SD card."), N_("Removed from favorites."),
        N_("The favorites are full."), N_("Added to favorites."), N_("The settings couldn't be saved on the SD card."),
        N_("That language couldn't be read."), N_("The dictionary couldn't be read."), N_("KaiJisho is up to date."),
        N_("Already on it."), N_("Update it in Brewstore."), N_("Close KaiJisho and open it again to use the new version."),
        N_("GitHub couldn't be reached."), N_("GitHub's answer about the latest version couldn't be used."),
        N_("The network can't be used."), N_("The new version couldn't be downloaded."),
        N_("The download didn't match GitHub's checksum: nothing was changed."),
        N_("The new version couldn't be written to the card: nothing was changed."),
        N_("The deck for KaiCards and Anki couldn't be written on the SD card."),
    };
    static const char *const VERSIONED[] = {
        N_("KaiJisho %s is out, with new dictionary files: update it in Brewstore."),
        N_("KaiJisho %s is out: update it in Brewstore."), N_("KaiJisho %s is out: Settings > About installs it."),
        N_("KaiJisho %s is out, on its GitHub page."), N_("KaiJisho %s is installed: it runs from the next start."),
    };
    char line[NOTICE_TEXT_MAX];
    for (size_t i = 0; i < sizeof(PLAIN) / sizeof(PLAIN[0]) + sizeof(VERSIONED) / sizeof(VERSIONED[0]) + 3; i++) {
        size_t v = i - sizeof(PLAIN) / sizeof(PLAIN[0]);
        if (i < sizeof(PLAIN) / sizeof(PLAIN[0]))
            snprintf(line, sizeof(line), "%s", T(PLAIN[i]));
        else if (v < sizeof(VERSIONED) / sizeof(VERSIONED[0]))
            snprintf(line, sizeof(line), T(VERSIONED[v]), "10.10.10");
        else if (v == sizeof(VERSIONED) / sizeof(VERSIONED[0]))
            snprintf(line, sizeof(line),
                     T("KaiJisho %s is out and needs new dictionary files: get KaiJisho.nro from its GitHub page "
                       "(github.com/mizuiroame/kaijisho); it then downloads them. This version keeps working until then."),
                     "10.10.10");
        else if (v == sizeof(VERSIONED) / sizeof(VERSIONED[0]) + 1)
            snprintf(line, sizeof(line), T("%d favorites saved for Anki in %s. On a PC: Anki, File, Import."), 5000,
                     "sdmc:/brewstore/apps/kaijisho/favorites-anki.txt");
        else
            snprintf(line, sizeof(line), T("%d favorites saved for KaiCards and Anki in %s."), 5000,
                     "sdmc:/brewstore/apps/kaijisho/kaijisho-favorites-999.apkg");
        app->notices = (Notices){0};
        appNotice(app, NOTICE_INFO, line);
        uiTextsCut();
        draw(app);
        if (uiTextsCut())
            problem("a notice is cut", line);
    }
    snprintf(line, sizeof(line),
             T("KaiJisho %s is out and needs new dictionary files: get KaiJisho.nro from its GitHub page "
               "(github.com/mizuiroame/kaijisho); it then downloads them. This version keeps working until then."),
             "10.10.10");
    app->notices = (Notices){0};
    appNotice(app, NOTICE_INFO, line);
    g_now += 2000000000ull;  // In place.
    appUpdate(app, g_now);
    draw(app);
    char path[512];
    snprintf(path, sizeof(path), "%s/%s45-notice-new-data.ppm", g_dir, g_prefix);
    writePpm(path);
    app->notices = (Notices){0};
}

static void settingsScreens(App *app)
{
    static const char *const NAMES[] = {"41-settings-search", "42-settings-display", "43-settings-data", "44-settings-about"};
    press(app, HidNpadButton_Plus);
    shot(app, "40-menu");
    press(app, HidNpadButton_Plus);
    expect(app->panel == PANEL_EXIT, "+ again asks to exit");
    shot(app, "40-exit");
    press(app, HidNpadButton_B);
    appMenuChoose(app, MENU_SETTINGS);
    shot(app, "40-settings");
    for (int page = 0; page < 4; page++) {
        app->settings_cursor = page;
        press(app, HidNpadButton_A);
        shot(app, NAMES[page]);
        press(app, HidNpadButton_B);
        expect(app->settings_page == SET_MAIN && app->settings_cursor == page, "B goes back to its row");
    }
    tap(app, HIT_ROW, 3);
    for (int i = 0; i < 2; i++) {
        tap(app, HIT_ROW, i);
        shot(app, i ? "46-credits" : "45-sources");
        tap(app, HIT_PANEL_BACK, -2);
        expect(app->settings_page == SET_ABOUT && app->settings_cursor == i, "Back by touch");
    }
    updateScreens(app);
    press(app, HidNpadButton_B);
    tap(app, HIT_ROW, 2);
    tap(app, HIT_ROW, 6);  // Dictionary, Example sentences, Proper names, Look for new data, Download, Folder, Look again.
    expect(app->opened && app->status[0] == KD_DB_OK, "Look again opens the databases again");
    tap(app, HIT_PANEL_BACK, -2);
    tap(app, HIT_ROW, 0);
    bool english = app->prefs.start_english;
    tap(app, HIT_ROW_STEP, 1);
    expect(app->prefs.start_english != english, "a tap changes a value");
    press(app, HidNpadButton_Left);
    expect(app->prefs.start_english == english, "left changes it back");
    tap(app, HIT_PANEL_BACK, -2);
    tap(app, HIT_ROW, 1);
    int accent = app->prefs.accent;
    app->settings_cursor = 1;
    press(app, HidNpadButton_Right);
    expect(app->prefs.accent != accent, "right changes the color");
    press(app, HidNpadButton_Left);
    char language[sizeof(app->prefs.language)];
    snprintf(language, sizeof(language), "%s", app->prefs.language);
    app->settings_cursor = 0;
    press(app, HidNpadButton_Right);
    expect(strcmp(app->prefs.language, language) != 0 && app->panel == PANEL_SETTINGS,
           "right goes to the next language, as in the other Kai apps");
    shot(app, "47-language");
    press(app, HidNpadButton_Left);
    expect(strcmp(app->prefs.language, language) == 0, "left goes back to it");
    press(app, HidNpadButton_B);
    press(app, HidNpadButton_B);
    expect(app->panel == PANEL_NONE, "B closes Settings");
    tap(app, HIT_MENU_BUTTON, -2);
    expect(app->panel == PANEL_MENU, "the title opens the menu");
    tap(app, HIT_OVERLAY_OUT, -2);
    expect(app->panel == PANEL_NONE, "a tap outside closes it");
    tap(app, HIT_EXIT, -2);
    tap(app, HIT_EXIT_ITEM, 1);
    expect(!app->quit && app->panel == PANEL_NONE, "Cancel stays");
}

static void textSizes(App *app)
{
    // The whole app at each size: the lists, a word's and a kanji's pages, the menu, Settings and its texts.
    static const char *const NAMES[PREFS_TEXT_SIZES] = {"small", "medium", "large"};
    for (int size = 0; size < PREFS_TEXT_SIZES; size++) {
        char name[64];
        app->prefs.text_size = size;
        type(app, "食べさせられた");
        snprintf(name, sizeof(name), "50-text-%s-list", NAMES[size]);
        shot(app, name);
        type(app, "掛ける");
        press(app, HidNpadButton_A);
        snprintf(name, sizeof(name), "51-text-%s-word", NAMES[size]);
        shot(app, name);
        expect(app->link_count > 0, "the word's page has its kanji");
        tap(app, HIT_LINK, 0);
        g_now += 5200000000ull;
        snprintf(name, sizeof(name), "52-text-%s-kanji", NAMES[size]);
        shot(app, name);
        expect(appKanjiWordsTop(app) < appListBottom() - appRowH(app), "a kanji's words still show");
        press(app, HidNpadButton_B);
        press(app, HidNpadButton_B);
        press(app, HidNpadButton_Plus);
        snprintf(name, sizeof(name), "53-text-%s-menu", NAMES[size]);
        shot(app, name);
        appMenuChoose(app, MENU_SETTINGS);
        app->settings_cursor = 1;  // Display: the most rows.
        press(app, HidNpadButton_A);
        snprintf(name, sizeof(name), "54-text-%s-display", NAMES[size]);
        shot(app, name);
        press(app, HidNpadButton_B);
        tap(app, HIT_ROW, 3);
        tap(app, HIT_ROW, 0);
        snprintf(name, sizeof(name), "55-text-%s-sources", NAMES[size]);
        shot(app, name);
        tap(app, HIT_PANEL_BACK, -2);
        press(app, HidNpadButton_B);
        press(app, HidNpadButton_B);
        expect(app->panel == PANEL_NONE, "B closes Settings");
    }
    app->prefs.text_size = 1;
}

// Every key at random, and taps all over: nothing may break.
static void monkey(App *app, int rounds)
{
    static const uint64_t KEYS[] = {HidNpadButton_A, HidNpadButton_B, HidNpadButton_X, HidNpadButton_Y, HidNpadButton_L,
                                    HidNpadButton_R, HidNpadButton_ZL, HidNpadButton_ZR, HidNpadButton_Plus,
                                    HidNpadButton_Minus, HidNpadButton_Left, HidNpadButton_Right, HidNpadButton_Up,
                                    HidNpadButton_Down, HidNpadButton_StickRDown, HidNpadButton_StickRUp};
    static const char *const TEXTS[] = {"kanji", "か", "water", "食べました", "sal", "人", "\xFF\xE3", "a"};
    srand(7);
    for (int i = 0; i < rounds; i++) {
        g_now += 40000000ull;
        if (rand() % 6 == 0)
            g_preview_typed = TEXTS[rand() % 8];
        if (rand() % 3)
            appHandleButtons(app, KEYS[rand() % 16], g_now);
        else {
            int x = rand() % 1280, y = rand() % 720;
            appHandleTouch(app, true, x, y, g_now);
            if (rand() % 3 == 0)
                appHandleTouch(app, true, x, y + rand() % 300 - 150, g_now + 16000000);
            appHandleTouch(app, false, x, y, g_now + 60000000);
        }
        appDrawPen(app, rand() % 2, (float)(rand() % 201 - 100) / 100.0f, (float)(rand() % 201 - 100) / 100.0f, g_now);
        turn(app);
        if (i % 3 == 0)
            draw(app);
        app->quit = false;
    }
}

static void run(App *app, const char *language)
{
    snprintf(app->prefs.language, sizeof(app->prefs.language), "%s", language);
    expect(languageUse(language), "the language loads");
    settle(app);
    app->view = VIEW_HOME;
    app->tab = TAB_SEARCH;
    app->grid = app->found_list = (List){0, 0};
    app->prefs.favorites_by_reading = false;
    if (app->favorites.count) {  // Each language from none: the one before may have left some (holding a word).
        app->tab = TAB_FAVORITES;
        appMenuChoose(app, MENU_CLEAR_FAVORITES);
        tap(app, HIT_CONFIRM_ITEM, 0);
        expect(app->favorites.count == 0, "the favorites are removed");
        app->tab = TAB_SEARCH;
    }
    searchScreens(app);
    namesScreens(app);
    wordScreens(app);
    longWordScreens(app);
    kanjiScreens(app);
    drawScreens(app);
    listScreens(app);
    settingsScreens(app);
    noticeTexts(app);
    rightStick(app);
    dataScreens(app);
    noDataScreens(language);
    textSizes(app);
    type(app, "学校");  // Its example has German, French and Chinese, besides English.
    press(app, HidNpadButton_A);
    expect(app->detail && app->detail->examples.count > 0, "学校 has its example sentence");
    shot(app, "16-example");
    press(app, HidNpadButton_B);
}

static void withoutData(void)
{
    static App app;
    mkdir("home/empty", 0777);
    mkdir("home/empty/config", 0777);
    appInit(&app, "home/empty/config");
    settle(&app);
    shot(&app, "60-no-data");
    tap(&app, HIT_RETRY, -2);
    expect(app.opened && app.status[0] == KD_DB_MISSING, "it looks again");
    g_preview_typed = "taberu";
    press(&app, HidNpadButton_Y);
    press(&app, HidNpadButton_ZR);
    shot(&app, "61-no-data-kanji");
    press(&app, HidNpadButton_ZR);
    shot(&app, "62-no-favorites");
    appFree(&app);
}

#define FORMAT_AT 63  // The last byte of user_version, in the header.

static bool copyWithFormat(const char *from, const char *to, int format)
{
    static char buffer[1 << 16];
    FILE *in = fopen(from, "rb"), *out = fopen(to, "wb");
    size_t n, at = 0;
    while (in && out && (n = fread(buffer, 1, sizeof(buffer), in)) > 0) {
        if (at == 0)
            buffer[FORMAT_AT] = (char)format;
        fwrite(buffer, 1, n, out);
        at += n;
    }
    if (in)
        fclose(in);
    return out && fclose(out) == 0 && at > FORMAT_AT;
}

// Data of another version: it says so everywhere, and where to get the right one; nothing breaks.
static void otherVersion(const char *data, int format, const char *name)
{
    static App app;
    char from[512], path[128];
    mkdir("home/other", 0777);
    mkdir("home/other/config", 0777);
    mkdir("home/other/data", 0777);
    static const char *const FILES[] = {"kd2-core-20261201.db", "kd2-examples-20261201.db"};
    for (size_t i = 0; i < 2; i++) {
        snprintf(from, sizeof(from), "%s/%s", data, FILES[i]);
        snprintf(path, sizeof(path), "home/other/data/%s", FILES[i]);
        if (!copyWithFormat(from, path, format))
            problem("could not be copied", FILES[i]);
    }
    FILE *f = fopen("home/other/config/favorites.txt", "w");  // Kept from the version before.
    if (f) {
        fputs("1358280\t1\t食べる\tたべる\tto eat\n", f);
        fclose(f);
    }
    appInit(&app, "home/other/config");
    app.sys = (SysInfo){true, 21, 47, true, 80, false};
    settle(&app);
    KdDbStatus wanted = format < KD_FORMAT ? KD_DB_OLDER : KD_DB_NEWER;
    expect(app.status[0] == wanted && app.status[1] == wanted, "the other version is noticed");
    expect(app.notices.count == 1, "and the example sentences' is told");
    snprintf(path, sizeof(path), "63-%s", name);
    shot(&app, path);
    tap(&app, HIT_RETRY, -2);
    type(&app, "taberu");
    expect(app.results && app.results->count == 0, "a search finds nothing");
    press(&app, HidNpadButton_ZR);
    tap(&app, HIT_RETRY, -2);
    press(&app, HidNpadButton_Minus);
    finger(&app, 100, 350, 460, 345);
    for (int i = 0; i < 300 && app.hand_waiting; i++)
        turn(&app);
    expect(app.found_count == 0, "nor does writing");
    tap(&app, HIT_TAB, TAB_FAVORITES);
    press(&app, HidNpadButton_A);
    expect(app.view == VIEW_WORD, "a favorite opens its page");
    snprintf(path, sizeof(path), "64-%s-favorite", name);
    shot(&app, path);
    press(&app, HidNpadButton_B);
    monkey(&app, 300);
    appFree(&app);
}

// The README's pictures, with the data that's published: without the Spanish.
static void readmePictures(const char *data)
{
    static App app;
    char from[512];
    mkdir("home/readme", 0777);
    mkdir("home/readme/config", 0777);
    mkdir("home/readme/data", 0777);
    static const char *const FILES[] = {"kd2-core-20261201.db", "kd2-examples-20261201.db"};
    for (size_t i = 0; i < 2; i++) {
        char to[128];
        snprintf(from, sizeof(from), "%s/%s", data, FILES[i]);
        snprintf(to, sizeof(to), "home/readme/data/%s", FILES[i]);
        unlink(to);
        if (symlink(from, to) != 0)
            problem("could not be linked", FILES[i]);
    }
    expect(languageUse("en"), "English");
    appInit(&app, "home/readme/config");
    app.sys = (SysInfo){true, 21, 47, true, 80, false};
    settle(&app);
    g_prefix = "readme-";
    expect(app.status[2] == KD_DB_MISSING, "no Spanish in the pictures");
    type(&app, "食べさせられた");
    press(&app, HidNpadButton_Y);
    shot(&app, "search");
    type(&app, "掛ける");
    press(&app, HidNpadButton_A);
    shot(&app, "word");
    press(&app, HidNpadButton_B);
    type(&app, "勉強");
    press(&app, HidNpadButton_A);
    tap(&app, HIT_LINK, 1);
    g_now += 5200000000ull;
    shot(&app, "kanji");
    appFree(&app);
}

int main(int argc, char **argv)
{
    static App app;
    if (argc < 3)
        return 2;
    g_dir = argv[1];
    setvbuf(stdout, NULL, _IOLBF, 0);  // Each problem as it's found, even if the run is cut short.
    mkdir("home", 0777);
    mkdir(HOME_FOLDER, 0777);
    mkdir(CONFIG, 0777);
    remove(CONFIG "/settings.txt");
    remove(CONFIG "/favorites.txt");
    remove(CONFIG "/history.txt");
    unlink(HOME_FOLDER "/data");  // A link of the last time.
    if (symlink(argv[2], HOME_FOLDER "/data") != 0)
        printf("(the data could not be linked)\n");
    if (!fontInit())
        return 3;
    printf("Japanese fonts: %d\n", fontFallbackCount());
    appInit(&app, CONFIG);
    app.sys = (SysInfo){true, 21, 47, true, 80, false};
    settle(&app);
    expect(app.status[0] == KD_DB_OK && app.status[1] == KD_DB_OK, "the databases open");
    expect(app.status[2] == KD_DB_MISSING, "a Spanish meanings file there isn't opened: meanings are English only");
    if (getenv("PREVIEW_ONLY")) {  // Only Settings: quick.
        settingsScreens(&app);
        appFree(&app);
        fontExit();
        printf("%d checks, %d arrows, %d problems\n", g_checks, g_arrows, g_problems);
        return g_problems ? 1 : 0;
    }
    static const char *const LANGUAGES[] = {"en", "es", "de", "fr", "it", "pt", "ja", "ko", "zh"};
    for (size_t i = 0; i < sizeof(LANGUAGES) / sizeof(LANGUAGES[0]); i++) {
        static char prefix[8];
        snprintf(prefix, sizeof(prefix), "%s-", LANGUAGES[i]);
        g_prefix = i ? prefix : "";
        if (!getenv("PREVIEW_LANG") || !strcmp(getenv("PREVIEW_LANG"), LANGUAGES[i]))
            run(&app, LANGUAGES[i]);
    }
    g_prefix = "";
    const char *only = getenv("PREVIEW_LANG");
    if (only && strcmp(only, "en") != 0) {  // One other language: its screens only (the rest is English).
        appFree(&app);
        fontExit();
        printf("%d checks, %d targets, %d arrows, %d problems\n", g_checks, g_targets, g_arrows, g_problems);
        return g_problems ? 1 : 0;
    }
    monkey(&app, 4000);
    appFree(&app);
    withoutData();
    expect(languageUse("en"), "English");
    g_prefix = "";
    otherVersion(argv[2], KD_FORMAT - 1, "older-data");
    otherVersion(argv[2], KD_FORMAT + 1, "newer-data");
    readmePictures(argv[2]);
    fontExit();
    printf("%d checks, %d targets, %d arrows, %d problems\n", g_checks, g_targets, g_arrows, g_problems);
    return g_problems ? 1 : 0;
}
