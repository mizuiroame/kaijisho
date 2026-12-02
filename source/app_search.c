// SPDX-License-Identifier: AGPL-3.0-or-later
// The Search tab: what was typed, which way it's looked for, and the answers.
#include <string.h>

#include "app.h"
#include "keyboard_system.h"
#include "kd_kana.h"
#include "kd_text.h"
#include "lang.h"

static bool hasJapanese(const char *text)
{
    size_t size = strlen(text);
    for (size_t at = 0; at < size;) {
        uint32_t cp;
        at += (size_t)kdDecode(text + at, size - at, &cp);
        if (kdIsJapanese(cp))
            return true;
    }
    return false;
}

static void ask(App *app)
{
    app->search_list = (List){0, 0};
    kdResultsFree(app->results);
    app->results = NULL;
    kdResultsFree(app->names_only);
    app->names_only = NULL;
    app->searching = app->worker && app->query[0];
    if (app->searching)
        app->search_ticket = kdWorkerSearch(app->worker, app->ask, app->query);
}

void appStartSearch(App *app, const char *query, KdAsk way)
{
    const char *text = query + strspn(query, " ");
    kdCopy(app->query, sizeof(app->query), text, strlen(text));
    app->ask = hasJapanese(app->query) ? KD_ASK_JAPANESE : way;
    app->search_is_first = true;
    app->view = VIEW_HOME;
    app->tab = TAB_SEARCH;
    app->nav_count = 0;
    ask(app);
}

void appTypeSearch(App *app)
{
    char typed[KD_QUERY_MAX];
    SystemKeyboardResult result = systemKeyboardInput(T("Japanese, romaji or a meaning"), app->query, typed,
                                                      sizeof(typed), 80);
    if (result == SYSTEM_KEYBOARD_UNAVAILABLE)
        appNotice(app, NOTICE_ERROR, T("The keyboard couldn't be opened."));
    if (result != SYSTEM_KEYBOARD_OK || !typed[strspn(typed, " ")])
        return;
    appStartSearch(app, typed, app->prefs.start_english ? KD_ASK_ENGLISH : KD_ASK_JAPANESE);
}

void appSetAsk(App *app, KdAsk way)
{
    if (way == app->ask || (way != KD_ASK_JAPANESE && way != KD_ASK_ENGLISH))
        return;
    app->ask = way;
    app->search_is_first = false;
    ask(app);
}

static int wordCount(const KdResults *results)
{
    int count = 0;
    while (count < results->count && results->rows[count].hit.match != KD_MATCH_NAME)
        count++;  // The names come after the words.
    return count;
}

// A text just typed with no answers one way is looked for the other: "house" isn't romaji of a word. "rose" may be
// romaji of a name: with no words, the meaning is looked for too, and the names kept for then.
static bool tryOtherWay(App *app, KdResults *results)
{
    if (!app->search_is_first || wordCount(results) > 0 || results->failed || hasJapanese(app->query))
        return false;
    app->search_is_first = false;
    if (app->ask == KD_ASK_JAPANESE)
        app->ask = KD_ASK_ENGLISH;
    else if (kdLooksRomaji(app->query))
        app->ask = KD_ASK_JAPANESE;
    else
        return false;
    ask(app);
    if (results->count > 0) {
        app->names_only = results;
        return true;
    }
    kdResultsFree(results);
    return true;
}

void appTakeResults(App *app)
{
    KdResults *results = app->worker ? kdWorkerTakeResults(app->worker) : NULL;
    if (!results)
        return;
    if (results->ticket != app->search_ticket) {
        kdResultsFree(results);
        return;
    }
    if (tryOtherWay(app, results))
        return;  // It took results.
    if (results->count == 0 && !results->failed && app->names_only) {
        kdResultsFree(results);
        results = app->names_only;  // Nothing the other way: the names, and the way they were found.
        app->ask = KD_ASK_JAPANESE;
    } else {
        kdResultsFree(app->names_only);
    }
    app->names_only = NULL;
    app->searching = false;
    kdResultsFree(app->results);
    app->results = results;
    if (results->failed)
        appNotice(app, NOTICE_ERROR, T("The dictionary couldn't be read."));
}
