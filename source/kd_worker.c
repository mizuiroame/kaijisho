// SPDX-License-Identifier: AGPL-3.0-or-later
#include "kd_worker.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kd_kana.h"
#include "kd_text.h"

#define STACK_SIZE (512 * 1024)

struct KdWorker {
    // Only the thread's, except that kdWorkerCore gives core's tags once opened is set.
    KdDb *dbs[KD_PACKAGES];
    KdSearch *search;
    KdHits hits;
    uint32_t running;  // The search under way.
    char paths[KD_PACKAGES][KD_PATH_MAX];

    atomic_uint wanted;  // The last search asked for: one under way stops when it isn't that.
    atomic_bool quit;

    pthread_t thread;
    pthread_mutex_t lock;  // For all below.
    pthread_cond_t wake;
    bool opened;
    KdDbStatus status[KD_PACKAGES];
    uint32_t tickets;
    bool has_search, has_detail;
    KdAsk ask;
    char query[KD_QUERY_MAX];
    uint32_t search_ticket, detail_ticket;
    int detail_entry;
    KdResults *results;
    KdDetail *detail;
};

void kdResultsFree(KdResults *results)
{
    if (!results)
        return;
    free(results->rows);
    free(results);
}

void kdDetailFree(KdDetail *detail)
{
    if (!detail)
        return;
    kdEntryFree(&detail->entry);
    kdEntryFree(&detail->spanish);
    kdExamplesFree(&detail->examples);
    free(detail);
}

static bool mustStop(void *data)
{
    KdWorker *w = data;
    return atomic_load(&w->quit) || atomic_load(&w->wanted) != w->running;
}

static void openAll(KdWorker *w)
{
    KdDbStatus status[KD_PACKAGES];
    for (int i = 0; i < KD_PACKAGES; i++) {
        status[i] = KD_DB_MISSING;
        if (w->paths[i][0])
            w->dbs[i] = kdDbOpen(w->paths[i], (KdPackage)i, &status[i]);
    }
    pthread_mutex_lock(&w->lock);
    memcpy(w->status, status, sizeof(status));
    w->opened = true;
    pthread_mutex_unlock(&w->lock);
}

static void runQuery(KdWorker *w, KdAsk ask, const char *query)
{
    KdDb *core = w->dbs[KD_PACKAGE_CORE], *spanish = w->dbs[KD_PACKAGE_SPANISH];
    w->hits.count = 0;
    w->hits.more = w->hits.stopped = false;
    if (!core)
        return;
    if (ask == KD_ASK_JAPANESE && kdLooksRomaji(query))
        kdSearchRomaji(w->search, core, query, &w->hits);
    else if (ask == KD_ASK_JAPANESE)
        kdSearchJapanese(w->search, core, query, &w->hits);
    else if (ask == KD_ASK_LOOKUP)
        kdLookupAt(w->search, core, query, &w->hits);
    else if (ask == KD_ASK_ENGLISH)
        kdSearchGloss(core, query, &w->hits);
    else if (spanish)
        kdSearchGloss(spanish, query, &w->hits);
}

static void fillRow(KdWorker *w, KdAsk ask, const KdEntry *entry, KdRow *row)
{
    const KdDb *core = w->dbs[KD_PACKAGE_CORE];
    const char *head = kdEntryHead(core, entry), *reading = kdEntryReading(core, entry);
    if (!head || kdEntryUsuallyKana(core, entry)) {
        const char *other = head ? head : "";
        kdCopy(row->head, sizeof(row->head), reading, strlen(reading));
        kdCopy(row->reading, sizeof(row->reading), other, strlen(other));
    } else {
        kdCopy(row->head, sizeof(row->head), head, strlen(head));
        kdCopy(row->reading, sizeof(row->reading), reading, strlen(reading));
    }
    KdEntry spanish;
    if (ask == KD_ASK_SPANISH && kdEntryLoadSpanish(w->dbs[KD_PACKAGE_SPANISH], entry->id, &spanish)) {
        kdEntrySummary(&spanish, row->gloss, sizeof(row->gloss));
        kdEntryFree(&spanish);
    } else {
        kdEntrySummary(entry, row->gloss, sizeof(row->gloss));
    }
}

// The rows of the hits; false if it was stopped.
static bool fillRows(KdWorker *w, KdResults *r)
{
    r->rows = calloc((size_t)w->hits.count + 1, sizeof(*r->rows));
    if (!r->rows)
        r->failed = true;
    for (int i = 0; r->rows && i < w->hits.count; i++) {
        if (mustStop(w))
            return false;
        KdEntry entry;
        if (!kdEntryLoad(w->dbs[KD_PACKAGE_CORE], w->hits.items[i].entry, &entry)) {
            r->failed = !mustStop(w);
            continue;
        }
        KdRow *row = &r->rows[r->count++];
        row->hit = w->hits.items[i];
        fillRow(w, r->ask, &entry, row);
        kdEntryFree(&entry);
    }
    return !mustStop(w);
}

static void doSearch(KdWorker *w, KdAsk ask, const char *query, uint32_t ticket)
{
    KdResults *r = calloc(1, sizeof(*r));
    if (!r)
        return;
    r->ticket = ticket;
    r->ask = ask;
    w->running = ticket;
    for (int i = 0; i < KD_PACKAGES; i++)
        if (w->dbs[i])
            kdDbSetStop(w->dbs[i], mustStop, w);
    runQuery(w, ask, query);
    r->more = w->hits.more;
    bool complete = !mustStop(w);
    if (complete) {
        r->failed = w->hits.stopped || !w->dbs[KD_PACKAGE_CORE] ||
                    (ask == KD_ASK_SPANISH && !w->dbs[KD_PACKAGE_SPANISH]);
        complete = r->failed || fillRows(w, r);
    }
    for (int i = 0; i < KD_PACKAGES; i++)
        if (w->dbs[i])
            kdDbSetStop(w->dbs[i], NULL, NULL);
    pthread_mutex_lock(&w->lock);
    if (complete && ticket == w->search_ticket) {
        KdResults *old = w->results;
        w->results = r;
        r = old;
    }
    pthread_mutex_unlock(&w->lock);
    kdResultsFree(r);
}

static void doDetail(KdWorker *w, int entry, uint32_t ticket)
{
    KdDetail *d = calloc(1, sizeof(*d));
    if (!d)
        return;
    d->ticket = ticket;
    if (w->dbs[KD_PACKAGE_CORE])
        d->found = kdEntryLoad(w->dbs[KD_PACKAGE_CORE], entry, &d->entry);
    if (d->found && w->dbs[KD_PACKAGE_SPANISH])
        kdEntryLoadSpanish(w->dbs[KD_PACKAGE_SPANISH], entry, &d->spanish);
    if (d->found && w->dbs[KD_PACKAGE_EXAMPLES])
        kdExamplesLoad(w->dbs[KD_PACKAGE_EXAMPLES], entry, &d->examples);
    pthread_mutex_lock(&w->lock);
    if (ticket == w->detail_ticket) {
        KdDetail *old = w->detail;
        w->detail = d;
        d = old;
    }
    pthread_mutex_unlock(&w->lock);
    kdDetailFree(d);
}

// Waits for a request and does it; a word's detail goes before a search. False to end.
static bool serve(KdWorker *w)
{
    char query[KD_QUERY_MAX];
    pthread_mutex_lock(&w->lock);
    while (!atomic_load(&w->quit) && !w->has_search && !w->has_detail)
        pthread_cond_wait(&w->wake, &w->lock);
    bool quit = atomic_load(&w->quit), detail = w->has_detail;
    KdAsk ask = w->ask;
    int entry = w->detail_entry;
    uint32_t ticket = detail ? w->detail_ticket : w->search_ticket;
    memcpy(query, w->query, sizeof(query));
    if (detail)
        w->has_detail = false;
    else
        w->has_search = false;
    pthread_mutex_unlock(&w->lock);
    if (quit)
        return false;
    if (detail)
        doDetail(w, entry, ticket);
    else
        doSearch(w, ask, query, ticket);
    return true;
}

static void *workerMain(void *data)
{
    KdWorker *w = data;
    openAll(w);
    while (serve(w))
        ;
    for (int i = 0; i < KD_PACKAGES; i++)
        kdDbClose(w->dbs[i]);
    return NULL;
}

static bool startThread(KdWorker *w)
{
    pthread_attr_t attr;
    if (pthread_attr_init(&attr) != 0)
        return false;
    pthread_attr_setstacksize(&attr, STACK_SIZE);
    bool good = pthread_create(&w->thread, &attr, workerMain, w) == 0;
    pthread_attr_destroy(&attr);
    return good;
}

KdWorker *kdWorkerNew(const char *folder, const char *const files[KD_PACKAGES])
{
    KdWorker *w = calloc(1, sizeof(*w));
    if (!w)
        return NULL;
    for (int i = 0; i < KD_PACKAGES; i++)
        if (files[i] && files[i][0]) {
            int size = snprintf(w->paths[i], KD_PATH_MAX, "%s/%s", folder, files[i]);
            if (size >= KD_PATH_MAX)
                w->paths[i][0] = 0;
        }
    w->search = kdSearchNew();
    pthread_mutex_init(&w->lock, NULL);
    pthread_cond_init(&w->wake, NULL);
    if (w->search && startThread(w))
        return w;
    pthread_cond_destroy(&w->wake);
    pthread_mutex_destroy(&w->lock);
    kdSearchFree(w->search);
    free(w);
    return NULL;
}

void kdWorkerFree(KdWorker *worker)
{
    if (!worker)
        return;
    pthread_mutex_lock(&worker->lock);
    atomic_store(&worker->quit, true);
    pthread_cond_signal(&worker->wake);
    pthread_mutex_unlock(&worker->lock);
    pthread_join(worker->thread, NULL);
    pthread_cond_destroy(&worker->wake);
    pthread_mutex_destroy(&worker->lock);
    kdResultsFree(worker->results);
    kdDetailFree(worker->detail);
    kdSearchFree(worker->search);
    free(worker);
}

bool kdWorkerStatus(KdWorker *worker, KdDbStatus status[KD_PACKAGES])
{
    pthread_mutex_lock(&worker->lock);
    bool opened = worker->opened;
    memcpy(status, worker->status, sizeof(worker->status));
    pthread_mutex_unlock(&worker->lock);
    return opened;
}

const KdDb *kdWorkerCore(KdWorker *worker)
{
    pthread_mutex_lock(&worker->lock);
    const KdDb *core = worker->opened ? worker->dbs[KD_PACKAGE_CORE] : NULL;
    pthread_mutex_unlock(&worker->lock);
    return core;
}

uint32_t kdWorkerSearch(KdWorker *worker, KdAsk ask, const char *text)
{
    pthread_mutex_lock(&worker->lock);
    uint32_t ticket = ++worker->tickets;
    worker->ask = ask;
    kdCopy(worker->query, sizeof(worker->query), text, strlen(text));
    worker->search_ticket = ticket;
    worker->has_search = true;
    KdResults *old = worker->results;
    worker->results = NULL;
    atomic_store(&worker->wanted, ticket);
    pthread_cond_signal(&worker->wake);
    pthread_mutex_unlock(&worker->lock);
    kdResultsFree(old);
    return ticket;
}

uint32_t kdWorkerDetail(KdWorker *worker, int entry)
{
    pthread_mutex_lock(&worker->lock);
    uint32_t ticket = ++worker->tickets;
    worker->detail_entry = entry;
    worker->detail_ticket = ticket;
    worker->has_detail = true;
    KdDetail *old = worker->detail;
    worker->detail = NULL;
    pthread_cond_signal(&worker->wake);
    pthread_mutex_unlock(&worker->lock);
    kdDetailFree(old);
    return ticket;
}

KdResults *kdWorkerTakeResults(KdWorker *worker)
{
    pthread_mutex_lock(&worker->lock);
    KdResults *results = worker->results;
    worker->results = NULL;
    pthread_mutex_unlock(&worker->lock);
    return results;
}

KdDetail *kdWorkerTakeDetail(KdWorker *worker)
{
    pthread_mutex_lock(&worker->lock);
    KdDetail *detail = worker->detail;
    worker->detail = NULL;
    pthread_mutex_unlock(&worker->lock);
    return detail;
}
