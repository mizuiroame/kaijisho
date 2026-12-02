// SPDX-License-Identifier: AGPL-3.0-or-later
// The favorites as a deck for KaiCards and Anki (apkg.h). Its collection is SQLite, which has no locks here, so
// the worker's thread writes it (kdWorkerTask); the words go to it copied, in the order on screen.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "apkg.h"
#include "app.h"
#include "lang.h"

#define DECK_BASE "kaijisho-favorites"

typedef struct {
    KdTask task;  // First: the worker calls run with it.
    char path[APP_FOLDER_MAX + 48];
    int64_t now_ms;
    int count;
    Word words[];
} DeckTask;

static bool writeDeck(KdTask *task)
{
    DeckTask *d = (DeckTask *)task;
    ApkgNote *notes = calloc((size_t)(d->count > 0 ? d->count : 1), sizeof(*notes));
    if (!notes)
        return false;
    for (int i = 0; i < d->count; i++) {
        const Word *w = &d->words[i];
        notes[i] = (ApkgNote){w->entry, w->head, strcmp(w->reading, w->head) ? w->reading : "", w->gloss};
    }
    bool good = apkgWrite(d->path, notes, d->count, d->now_ms);
    free(notes);
    return good;
}

// Where it goes: the app's own folder, next to config (as the file for Anki), with a name not taken.
static bool deckPath(const App *app, char *out, size_t size)
{
    char folder[APP_FOLDER_MAX];
    snprintf(folder, sizeof(folder), "%s", app->folder);
    char *slash = strrchr(folder, '/');
    if (slash)
        *slash = 0;
    return apkgFreeName(folder, DECK_BASE, out, size);
}

static DeckTask *newTask(const App *app)
{
    DeckTask *d = calloc(1, sizeof(*d) + (size_t)app->order_count * sizeof(Word));
    if (!d || !deckPath(app, d->path, sizeof(d->path))) {
        free(d);
        return NULL;
    }
    d->task.run = writeDeck;
    d->now_ms = (int64_t)time(NULL) * 1000;
    for (int i = 0; i < app->order_count; i++) {
        int at = app->order[i];
        if (at >= 0 && at < app->favorites.count)
            d->words[d->count++] = app->favorites.items[at];
    }
    return d;
}

static void failed(App *app)
{
    appNotice(app, NOTICE_ERROR, T("The deck for KaiCards and Anki couldn't be written on the SD card."));
}

void appExportDeck(App *app)
{
    if (app->deck_ticket)  // One at a time: it's said when it's done.
        return;
    DeckTask *d = app->worker ? newTask(app) : NULL;
    if (!d) {
        failed(app);
        return;
    }
    snprintf(app->deck_path, sizeof(app->deck_path), "%s", d->path);
    app->deck_count = d->count;
    app->deck_ticket = kdWorkerTask(app->worker, &d->task);
}

void appDeckTick(App *app)
{
    KdTaskDone *done = app->deck_ticket && app->worker ? kdWorkerTakeTask(app->worker) : NULL;
    if (!done)
        return;
    bool mine = done->ticket == app->deck_ticket, ok = done->ok;
    free(done);
    if (!mine)
        return;
    app->deck_ticket = 0;
    if (!ok) {
        failed(app);
        return;
    }
    char line[NOTICE_TEXT_MAX];
    snprintf(line, sizeof(line), T("%d favorites saved for KaiCards and Anki in %s."), app->deck_count, app->deck_path);
    appNotice(app, NOTICE_DONE, line);
}
