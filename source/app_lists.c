// SPDX-License-Identifier: AGPL-3.0-or-later
// The lists of words: a search's results, the favorites and the history.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app.h"
#include "gfx.h"
#include "kd_text.h"
#include "lang.h"
#include "tagnames.h"

int appListCount(const App *app, HomeTab tab)
{
    switch (tab) {
        case TAB_SEARCH: return app->results ? app->results->count : 0;
        case TAB_FAVORITES: return app->order_count;
        case TAB_HISTORY: return app->history.count;
        default: return 0;
    }
}

static void fromWord(const Word *word, ListWord *out)
{
    *out = (ListWord){.entry = word->entry, .head = word->head, .reading = word->reading, .gloss = word->gloss,
                      .when = word->when};
}

bool appListWord(const App *app, HomeTab tab, int index, ListWord *out)
{
    if (index < 0 || index >= appListCount(app, tab))
        return false;
    if (tab == TAB_SEARCH) {
        const KdRow *row = &app->results->rows[index];
        *out = (ListWord){.entry = row->hit.entry, .head = row->head, .reading = row->reading, .gloss = row->gloss,
                          .hit = &row->hit, .jlpt = row->jlpt,
                          .kinds = row->hit.match == KD_MATCH_NAME ? row->kinds : NULL};
    } else {
        fromWord(tab == TAB_FAVORITES ? &app->favorites.items[app->order[index]] : &app->history.items[index], out);
    }
    return true;
}

List *appList(App *app, HomeTab tab)
{
    return tab == TAB_FAVORITES ? &app->favorites_list : tab == TAB_HISTORY ? &app->history_list : &app->search_list;
}

int appListTop(HomeTab tab)
{
    return tab == TAB_SEARCH ? SEARCH_TOP : LIST_TOP;
}

int appListBottom(void)
{
    return gfxLayoutHeight() - FOOTER_H;
}

int appListVisible(HomeTab tab)
{
    return appListBottom() - appListTop(tab);
}

int appRowH(const App *app)
{
    return (ROW_H * prefsTextScale(&app->prefs) + 50) / 100;
}

int appKanjiWordsTop(const App *app)
{
    return app->kanji_words_top > KANJI_WORDS_TOP ? app->kanji_words_top : KANJI_WORDS_TOP;
}

static int clampInt(int v, int low, int high)
{
    return v > high ? (high < low ? low : high) : v < low ? low : v;
}

void appListScroll(App *app, HomeTab tab, int by)
{
    List *list = appList(app, tab);
    list->scroll = clampInt(list->scroll + by, 0, appListCount(app, tab) * appRowH(app) - appListVisible(tab));
}

void appListMove(App *app, HomeTab tab, int by)
{
    List *list = appList(app, tab);
    int count = appListCount(app, tab), visible = appListVisible(tab);
    list->cursor = clampInt(list->cursor + by, 0, count - 1);
    int row = appRowH(app), top = list->cursor * row;
    if (top < list->scroll)
        list->scroll = top;
    if (top + row > list->scroll + visible)
        list->scroll = top + row - visible;
    appListScroll(app, tab, 0);
}

void appOpenRow(App *app, HomeTab tab, int index)
{
    ListWord word;
    if (!appListWord(app, tab, index, &word))
        return;
    if (appIsName(&word)) {
        appList(app, tab)->cursor = index;
        appSayName(app, &word);
        return;
    }
    appList(app, tab)->cursor = index;
    appListMove(app, tab, 0);
    app->source = tab;
    app->nav_count = 0;
    appOpenWord(app, word.entry);
}

bool appIsFavorite(const App *app, int entry)
{
    return wordListFind(&app->favorites, entry) >= 0;
}

void appSaveList(App *app, const WordList *list)
{
    if (!wordListSave(list))
        appNotice(app, NOTICE_ERROR, T("The list couldn't be saved on the SD card."));
}

#define ANKI_FILE "favorites-anki.txt"

void appExportFavorites(App *app)
{
    char path[APP_FOLDER_MAX + 32], line[NOTICE_TEXT_MAX];
    snprintf(path, sizeof(path), "%s", app->folder);
    char *slash = strrchr(path, '/');  // Next to config, in the app's own folder.
    snprintf(slash ? slash + 1 : path, sizeof(path) - (size_t)(slash ? slash + 1 - path : 0), "%s", ANKI_FILE);
    if (!wordListExportAnki(&app->favorites, app->order, app->order_count, path)) {
        appNotice(app, NOTICE_ERROR, T("The file for Anki couldn't be written on the SD card."));
        return;
    }
    snprintf(line, sizeof(line), T("%d favorites saved for Anki in %s. On a PC: Anki, File, Import."), app->order_count,
             path);
    appNotice(app, NOTICE_DONE, line);
}

static const Word *g_sorted;  // qsort has no place for it; only the main thread sorts.

static int byReading(const void *a, const void *b)
{
    const Word *x = &g_sorted[*(const int *)a], *y = &g_sorted[*(const int *)b];
    int order = strcmp(x->reading[0] ? x->reading : x->head, y->reading[0] ? y->reading : y->head);
    return order ? order : x->entry < y->entry ? -1 : x->entry > y->entry;
}

void appSortFavorites(App *app)
{
    int count = app->favorites.count;
    int *order = realloc(app->order, ((size_t)count + 1) * sizeof(*order));
    if (!order) {
        app->order_count = 0;
        return;
    }
    app->order = order;
    app->order_count = count;
    for (int i = 0; i < count; i++)
        order[i] = i;
    if (app->prefs.favorites_by_reading && count > 1) {
        g_sorted = app->favorites.items;
        qsort(order, (size_t)count, sizeof(*order), byReading);
    }
    appListMove(app, TAB_FAVORITES, 0);
}

static void toWord(const ListWord *from, Word *out)
{
    memset(out, 0, sizeof(*out));
    out->entry = from->entry;
    out->when = (int64_t)time(NULL);
    kdCopy(out->head, sizeof(out->head), from->head, strlen(from->head));
    kdCopy(out->reading, sizeof(out->reading), from->reading, strlen(from->reading));
    kdCopy(out->gloss, sizeof(out->gloss), from->gloss, strlen(from->gloss));
}

void appToggleFavorite(App *app, const ListWord *from)
{
    Word word;
    toWord(from, &word);
    int at = wordListFind(&app->favorites, word.entry);
    if (at >= 0) {
        wordListRemove(&app->favorites, at);
        appNotice(app, NOTICE_INFO, T("Removed from favorites."));
    } else if (app->favorites.count >= FAVORITES_MAX) {
        appNotice(app, NOTICE_ERROR, T("The favorites are full."));
        return;
    } else if (wordListAdd(&app->favorites, &word)) {
        appNotice(app, NOTICE_DONE, T("Added to favorites."));
    }
    appSortFavorites(app);
    appSaveList(app, &app->favorites);
}

void appAddHistory(App *app, const ListWord *from)
{
    Word word;
    if (!app->prefs.keep_history)
        return;
    toWord(from, &word);
    wordListAdd(&app->history, &word);
    appSaveList(app, &app->history);
}

static const char *kindName(const char *code)
{
    if (strcmp(code, "fem") == 0)  // In JMdict it's "women's language": a name's means another thing.
        return T("female given name");
    if (strcmp(code, "masc") == 0)
        return T("male given name");
    return tagName(code, code);
}

void appNameLine(const ListWord *word, char *out, size_t size)
{
    char codes[KD_NAME_KINDS_MAX];
    size_t used = 0;
    out[0] = 0;
    kdCopy(codes, sizeof(codes), word->kinds, strlen(word->kinds));
    char *rest = NULL;
    for (char *code = strtok_r(codes, ",", &rest); code && used + 1 < size; code = strtok_r(NULL, ",", &rest)) {
        int n = snprintf(out + used, size - used, "%s%s", used ? ", " : "", kindName(code));
        used += n > 0 ? (size_t)n : 0;
    }
    if (used + 1 < size)
        snprintf(out + used, size - used, "%s%s", used ? ": " : "", word->gloss);
}

void appSayName(App *app, const ListWord *word)
{
    char kinds[NOTICE_TEXT_MAX - 200], line[NOTICE_TEXT_MAX];  // Room for the head and reading: the whole kinds.
    appNameLine(word, kinds, sizeof(kinds));
    if (word->reading[0])
        snprintf(line, sizeof(line), "%s (%s) %s", word->head, word->reading, kinds);
    else
        snprintf(line, sizeof(line), "%s %s", word->head, kinds);
    appNotice(app, NOTICE_INFO, line);
}
