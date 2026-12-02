// SPDX-License-Identifier: AGPL-3.0-or-later
// The pages of a word and of a kanji, opened one from another.
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "buttons.h"
#include "gfx.h"
#include "kd_text.h"
#include "lang.h"

#define SCROLL_STEP 60
#define SCROLL_STICK 24
#define SEE_SEPARATOR "・"

static Place *current(App *app)
{
    return app->nav_count ? &app->nav[app->nav_count - 1] : NULL;
}

// Asks for what the last place shows.
static void show(App *app)
{
    const Place *place = current(app);
    app->link_count = 0;
    app->page_height = 0;
    kineticStop(&app->kinetic);
    if (!place) {
        app->view = VIEW_HOME;
        return;
    }
    app->view = place->view;
    if (place->view == VIEW_WORD) {
        kdDetailFree(app->detail);
        app->detail = NULL;
        app->detail_ticket = app->worker ? kdWorkerDetail(app->worker, place->id, app->prefs.language) : 0;
    } else {
        kdKanjiPageFree(app->kanji);
        app->kanji = NULL;
        app->kanji_ticket = app->worker ? kdWorkerKanji(app->worker, (uint32_t)place->id) : 0;
    }
}

void appPageReload(App *app)
{
    if (app->view == VIEW_WORD)
        show(app);
}

static void push(App *app, View view, int id)
{
    if (app->nav_count == NAV_MAX) {  // The oldest is forgotten.
        memmove(app->nav, app->nav + 1, (NAV_MAX - 1) * sizeof(Place));
        app->nav_count--;
    }
    app->nav[app->nav_count++] = (Place){.view = view, .id = id};
    show(app);
}

void appOpenWord(App *app, int entry)
{
    push(app, VIEW_WORD, entry);
}

void appOpenKanji(App *app, uint32_t cp)
{
    push(app, VIEW_KANJI, (int)cp);
}

void appBack(App *app)
{
    if (app->nav_count > 0)
        app->nav_count--;
    show(app);
}

static void addLink(App *app, LinkKind kind, uint32_t cp, const char *text, size_t size)
{
    for (int i = 0; i < app->link_count; i++)
        if (app->links[i].kind == kind && app->links[i].cp == cp && kind == LINK_KANJI)
            return;
    if (app->link_count >= LINKS_MAX)
        return;
    Link *link = &app->links[app->link_count++];
    *link = (Link){.kind = kind, .cp = cp};
    kdCopy(link->text, sizeof(link->text), text, size);
}

static void addKanjiLinks(App *app, const char *text)
{
    size_t size = strlen(text);
    for (size_t at = 0; at < size;) {
        uint32_t cp;
        int bytes = kdDecode(text + at, size - at, &cp);
        if (kdIsKanji(cp))
            addLink(app, LINK_KANJI, cp, text + at, (size_t)bytes);
        at += (size_t)bytes;
    }
}

// "丸・まる・1" refers to 丸.
static void addSeeLinks(App *app, const KdTexts *see)
{
    for (int i = 0; i < see->count; i++) {
        const char *end = strstr(see->items[i], SEE_SEPARATOR);
        size_t size = end ? (size_t)(end - see->items[i]) : strlen(see->items[i]);
        if (size > 0)
            addLink(app, LINK_WORD, 0, see->items[i], size);
    }
}

// The links of the page, in the order they're drawn: the kanji, then each sense's words.
static void makeLinks(App *app)
{
    const KdEntry *e = &app->detail->entry;
    app->link_count = 0;
    for (int i = 0; i < e->kanji_count; i++)
        addKanjiLinks(app, e->kanji[i].text);
    for (int i = 0; i < e->sense_count; i++) {
        addSeeLinks(app, &e->senses[i].see);
        addSeeLinks(app, &e->senses[i].opposite);
    }
}

static void pageWord(const App *app, ListWord *out, char *gloss, size_t size)
{
    const KdDb *core = kdWorkerDb(app->worker, KD_PACKAGE_CORE);
    const KdEntry *e = &app->detail->entry;
    const char *head = kdEntryHead(core, e), *reading = kdEntryReading(core, e);
    bool kana = !head || kdEntryUsuallyKana(core, e);
    kdEntrySummary(e, gloss, size);
    *out = (ListWord){.entry = e->id, .head = kana ? reading : head, .reading = kana ? (head ? head : "") : reading,
                      .gloss = gloss};
}

static void takeDetail(App *app)
{
    KdDetail *detail = kdWorkerTakeDetail(app->worker);
    if (!detail || detail->ticket != app->detail_ticket) {
        kdDetailFree(detail);
        return;
    }
    kdDetailFree(app->detail);
    app->detail = detail;
    if (!detail->found)
        return;
    makeLinks(app);
    char gloss[200];
    ListWord word;
    pageWord(app, &word, gloss, sizeof(gloss));
    // Going through the history itself doesn't change its order.
    bool walking = app->source == TAB_HISTORY && app->nav_count == 1 && wordListFind(&app->history, word.entry) >= 0;
    if (!walking)
        appAddHistory(app, &word);
}

void appTakePages(App *app)
{
    if (!app->worker)
        return;
    takeDetail(app);
    KdKanjiPage *page = kdWorkerTakeKanji(app->worker);
    if (!page || page->ticket != app->kanji_ticket) {
        kdKanjiPageFree(page);
        return;
    }
    kdKanjiPageFree(app->kanji);
    app->kanji = page;
    app->strokes_start_ns = app->now_ns;
}

void appReplayStrokes(App *app)
{
    app->strokes_start_ns = app->now_ns;
}

void appPageScroll(App *app, int by)
{
    Place *place = current(app);
    if (!place)
        return;
    int visible = appListBottom() - (place->view == VIEW_WORD ? PAGE_TOP : appKanjiWordsTop(app));
    int content = place->view == VIEW_WORD ? app->page_height : app->kanji ? app->kanji->word_count * appRowH(app) : 0;
    int most = content > visible ? content - visible : 0;
    place->scroll += by;
    place->scroll = place->scroll > most ? most : place->scroll;
    place->scroll = place->scroll < 0 ? 0 : place->scroll;
}

void appOpenLink(App *app, int index)
{
    if (index < 0 || index >= app->link_count)
        return;
    const Link *link = &app->links[index];
    current(app)->link = index;
    if (link->kind == LINK_KANJI) {
        appOpenKanji(app, link->cp);
    } else {
        char text[sizeof(link->text)];  // The links change with the search.
        memcpy(text, link->text, sizeof(text));
        appStartSearch(app, text, KD_ASK_JAPANESE);
    }
}

void appStep(App *app, int by)
{
    if (app->view != VIEW_WORD || app->nav_count != 1)
        return;
    List *list = appList(app, app->source);
    ListWord word;
    if (!appListWord(app, app->source, list->cursor + by, &word) || appIsName(&word))  // Names have no page.
        return;
    appListMove(app, app->source, by);
    app->nav_count = 0;
    appOpenWord(app, word.entry);
}

void appPageFavorite(App *app)
{
    if (!app->detail || !app->detail->found)
        return;
    char gloss[200];
    ListWord word;
    pageWord(app, &word, gloss, sizeof(gloss));
    appToggleFavorite(app, &word);
}

static void wordButtons(App *app, uint64_t pressed)
{
    Place *place = current(app);
    if (pressed & HidNpadButton_A)
        appOpenLink(app, place->link);
    else if (pressed & HidNpadButton_X)
        appPageFavorite(app);
    else if (pressed & HidNpadButton_Y)
        appTypeSearch(app);
    else if (pressed & (HidNpadButton_L | HidNpadButton_R))
        appStep(app, pressed & HidNpadButton_L ? -1 : 1);
    else if ((pressed & (HidNpadButton_Left | HidNpadButton_StickLLeft)) && place->link > 0)
        place->link--;
    else if ((pressed & (HidNpadButton_Right | HidNpadButton_StickLRight)) && place->link + 1 < app->link_count)
        place->link++;
    else if (pressed & (BUTTONS_UP | BUTTONS_DOWN))
        appPageScroll(app, pressed & BUTTONS_UP ? -SCROLL_STEP : SCROLL_STEP);
}

static void kanjiButtons(App *app, uint64_t pressed)
{
    Place *place = current(app);
    int count = app->kanji ? app->kanji->word_count : 0;
    if ((pressed & HidNpadButton_A) && place->link < count)
        appOpenWord(app, app->kanji->words[place->link].hit.entry);
    else if (pressed & HidNpadButton_X)
        appReplayStrokes(app);
    else if (pressed & HidNpadButton_Y)
        appTypeSearch(app);
    else if (pressed & (BUTTONS_UP | BUTTONS_DOWN)) {
        place->link += pressed & BUTTONS_UP ? -1 : 1;
        place->link = place->link >= count ? count - 1 : place->link;
        place->link = place->link < 0 ? 0 : place->link;
        int row = appRowH(app), top = place->link * row, visible = appListBottom() - appKanjiWordsTop(app);
        if (top < place->scroll)
            appPageScroll(app, top - place->scroll);
        else if (top + row > place->scroll + visible)
            appPageScroll(app, top + row - visible - place->scroll);
    }
}

void appPageButtons(App *app, uint64_t pressed)
{
    if (pressed & HidNpadButton_B)
        appBack(app);
    else if (pressed & (HidNpadButton_StickRUp | HidNpadButton_StickRDown))
        appPageScroll(app, pressed & HidNpadButton_StickRUp ? -SCROLL_STICK * 3 : SCROLL_STICK * 3);
    else if (app->view == VIEW_WORD)
        wordButtons(app, pressed);
    else
        kanjiButtons(app, pressed);
}
