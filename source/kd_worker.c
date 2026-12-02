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
#define KANJI_WORDS 60

// In the order they're served when several wait.
typedef enum { JOB_DETAIL, JOB_KANJI, JOB_READING, JOB_HAND, JOB_SEARCH, JOB_INDEX, JOB_TASK, JOBS } Job;

typedef struct {
    Job job;
    uint32_t ticket;
    KdAsk ask;
    int number;  // An entry, or a kanji.
    char text[KD_QUERY_MAX];
    void *own;  // The request's own, freed after it: JOB_HAND's KdInk, JOB_TASK's KdTask.
} Request;

struct KdWorker {
    // Only the thread's, except that kdWorkerDb gives them, for what doesn't change, once opened is set.
    KdDb *dbs[KD_PACKAGES];
    KdSearch *search;
    KdHits hits;
    KdHand *hand;  // Made when it's first needed.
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
    bool waiting[JOBS];
    Request requests[JOBS];  // The last of each; its ticket says which answer is still good.
    void *answers[JOBS];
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

void kdKanjiPageFree(KdKanjiPage *page)
{
    if (!page)
        return;
    kdKanjiFree(&page->kanji);
    kdDrawingFree(&page->drawing);
    kdEntryFree(&page->spanish);
    free(page->words);
    free(page);
}

void kdKanjiIndexFree(KdKanjiIndex *index)
{
    if (!index)
        return;
    kdComponentsFree(&index->components);
    free(index->kanji);
    free(index);
}

void kdKanjiFoundFree(KdKanjiFound *found)
{
    free(found);
}

void kdHandFoundFree(KdHandFound *found)
{
    free(found);
}

static void freeAnswer(Job job, void *answer)
{
    switch (job) {
        case JOB_DETAIL: kdDetailFree(answer); break;
        case JOB_KANJI: kdKanjiPageFree(answer); break;
        case JOB_READING: kdKanjiFoundFree(answer); break;
        case JOB_HAND: kdHandFoundFree(answer); break;
        case JOB_SEARCH: kdResultsFree(answer); break;
        case JOB_INDEX: kdKanjiIndexFree(answer); break;
        case JOB_TASK: free(answer); break;
        case JOBS: break;
    }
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
    row->jlpt = entry->jlpt;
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

static void setStop(KdWorker *w, bool on)
{
    for (int i = 0; i < KD_PACKAGES; i++)
        if (w->dbs[i])
            kdDbSetStop(w->dbs[i], on ? mustStop : NULL, w);
}

// The proper names of a Japanese or romaji search, as rows after the words; false if it was stopped.
static bool addNames(KdWorker *w, KdResults *r, const char *query)
{
    KdName names[KD_NAMES_MAX];
    KdDb *db = w->dbs[KD_PACKAGE_NAMES];
    int count = db ? kdNamesSearch(db, query, names, KD_NAMES_MAX) : 0;
    KdRow *rows = count > 0 ? realloc(r->rows, ((size_t)r->count + (size_t)count) * sizeof(*rows)) : NULL;
    if (rows)
        r->rows = rows;
    for (int i = 0; rows && i < count; i++) {
        KdRow *row = &r->rows[r->count++];
        *row = (KdRow){.hit = {.entry = names[i].id, .match = KD_MATCH_NAME}};
        kdCopy(row->head, sizeof(row->head), names[i].head, strlen(names[i].head));
        kdCopy(row->reading, sizeof(row->reading), names[i].reading, strlen(names[i].reading));
        kdCopy(row->gloss, sizeof(row->gloss), names[i].trans, strlen(names[i].trans));
        kdCopy(row->kinds, sizeof(row->kinds), names[i].kinds, strlen(names[i].kinds));
    }
    return !mustStop(w);
}

// NULL when a newer search stopped it.
static KdResults *doSearch(KdWorker *w, const Request *q)
{
    KdResults *r = calloc(1, sizeof(*r));
    if (!r)
        return NULL;
    r->ticket = q->ticket;
    r->ask = q->ask;
    w->running = q->ticket;
    setStop(w, true);
    runQuery(w, q->ask, q->text);
    r->more = w->hits.more;
    bool complete = !mustStop(w);
    if (complete) {
        r->failed = w->hits.stopped || !w->dbs[KD_PACKAGE_CORE] ||
                    (q->ask == KD_ASK_SPANISH && !w->dbs[KD_PACKAGE_SPANISH]);
        complete = r->failed || fillRows(w, r);
        if (complete && !r->failed && q->ask == KD_ASK_JAPANESE)
            complete = addNames(w, r, q->text);
    }
    setStop(w, false);
    if (complete)
        return r;
    kdResultsFree(r);
    return NULL;
}

static KdDetail *doDetail(KdWorker *w, const Request *q)
{
    KdDetail *d = calloc(1, sizeof(*d));
    if (!d)
        return NULL;
    d->ticket = q->ticket;
    if (w->dbs[KD_PACKAGE_CORE])
        d->found = kdEntryLoad(w->dbs[KD_PACKAGE_CORE], q->number, &d->entry);
    if (d->found && w->dbs[KD_PACKAGE_SPANISH])
        kdEntryLoadSpanish(w->dbs[KD_PACKAGE_SPANISH], q->number, &d->spanish);
    if (d->found && w->dbs[KD_PACKAGE_EXAMPLES])
        kdExamplesLoad(w->dbs[KD_PACKAGE_EXAMPLES], q->number, q->text, &d->examples);
    return d;
}

static KdKanjiPage *doKanji(KdWorker *w, const Request *q)
{
    KdKanjiPage *p = calloc(1, sizeof(*p));
    KdDb *core = w->dbs[KD_PACKAGE_CORE];
    if (!p)
        return NULL;
    p->ticket = q->ticket;
    uint32_t cp = (uint32_t)q->number;
    p->found = core && kdKanjiLoad(core, cp, &p->kanji);
    if (!p->found)
        return p;
    kdDrawingLoad(core, cp, &p->drawing);
    if (w->dbs[KD_PACKAGE_SPANISH])
        kdKanjiLoadSpanish(w->dbs[KD_PACKAGE_SPANISH], cp, &p->spanish);
    int words[KANJI_WORDS], count = kdKanjiWords(core, cp, words, KANJI_WORDS);
    p->words = calloc((size_t)count + 1, sizeof(*p->words));
    for (int i = 0; p->words && i < count; i++) {
        KdEntry entry;
        if (!kdEntryLoad(core, words[i], &entry))
            continue;
        KdRow *row = &p->words[p->word_count++];
        row->hit.entry = words[i];
        fillRow(w, KD_ASK_JAPANESE, &entry, row);
        kdEntryFree(&entry);
    }
    return p;
}

static KdKanjiIndex *doIndex(KdWorker *w, const Request *q)
{
    KdKanjiIndex *index = calloc(1, sizeof(*index));
    KdDb *core = w->dbs[KD_PACKAGE_CORE];
    if (!index)
        return NULL;
    index->ticket = q->ticket;
    if (core) {
        kdComponentsLoad(core, &index->components);
        index->kanji = kdKanjiInfos(core, &index->kanji_count);
    }
    return index;
}

static KdKanjiFound *doReading(KdWorker *w, const Request *q)
{
    KdKanjiFound *f = calloc(1, sizeof(*f));
    if (!f)
        return NULL;
    f->ticket = q->ticket;
    char kana[KD_ROMAJI_MAX][KD_WORD_MAX], key[KD_WORD_MAX];
    bool romaji = kdLooksRomaji(q->text);
    int readings = romaji ? kdRomajiToKana(q->text, kana) : 1;
    for (int i = 0; i < readings && f->count == 0 && w->dbs[KD_PACKAGE_CORE]; i++) {
        const char *text = romaji ? kana[i] : q->text;
        if (kdNormalize(text, strlen(text), key) > 0)
            f->count = kdKanjiByReading(w->dbs[KD_PACKAGE_CORE], key, f->found);
    }
    return f;
}

static KdHandFound *doHand(KdWorker *w, const Request *q)
{
    KdDb *core = w->dbs[KD_PACKAGE_CORE];
    KdHandFound *f = calloc(1, sizeof(*f));
    if (!f)
        return NULL;
    f->ticket = q->ticket;
    if (!w->hand && core) {
        int count = 0;
        KdKanjiInfo *infos = kdKanjiInfos(core, &count);
        w->hand = kdHandNew(core, infos, count);
        free(infos);
    }
    KdHandHit hits[KD_HAND_HITS];
    f->count = w->hand && q->own ? kdHandRecognize(w->hand, q->own, hits) : 0;
    for (int i = 0; i < f->count; i++)
        f->found[i] = hits[i].cp;
    return f;
}

// Something else that needs SQLite, which has no locks: it runs on this thread, after the queries waiting.
static KdTaskDone *doTask(const Request *q)
{
    KdTaskDone *done = calloc(1, sizeof(*done));
    if (!done)
        return NULL;
    done->ticket = q->ticket;
    KdTask *task = q->own;
    done->ok = task && task->run(task);
    return done;
}

static void *work(KdWorker *w, const Request *q)
{
    switch (q->job) {
        case JOB_DETAIL: return doDetail(w, q);
        case JOB_KANJI: return doKanji(w, q);
        case JOB_READING: return doReading(w, q);
        case JOB_HAND: return doHand(w, q);
        case JOB_SEARCH: return doSearch(w, q);
        case JOB_INDEX: return doIndex(w, q);
        case JOB_TASK: return doTask(q);
        case JOBS: break;
    }
    return NULL;
}

// Waits for a request and takes it; false to end.
static bool takeRequest(KdWorker *w, Request *out)
{
    int job = JOBS;
    pthread_mutex_lock(&w->lock);
    while (!atomic_load(&w->quit)) {
        for (job = 0; job < JOBS && !w->waiting[job];)
            job++;
        if (job < JOBS)
            break;
        pthread_cond_wait(&w->wake, &w->lock);
    }
    bool go = !atomic_load(&w->quit);
    if (go) {
        w->waiting[job] = false;
        *out = w->requests[job];
        w->requests[job].own = NULL;  // It's out's now.
    }
    pthread_mutex_unlock(&w->lock);
    return go;
}

static void giveAnswer(KdWorker *w, const Request *q, void *answer)
{
    pthread_mutex_lock(&w->lock);
    if (answer && q->ticket == w->requests[q->job].ticket) {
        void *old = w->answers[q->job];
        w->answers[q->job] = answer;
        answer = old;
    }
    pthread_mutex_unlock(&w->lock);
    freeAnswer(q->job, answer);
}

static void *workerMain(void *data)
{
    KdWorker *w = data;
    Request request;
    openAll(w);
    while (takeRequest(w, &request)) {
        giveAnswer(w, &request, work(w, &request));
        free(request.own);
    }
    kdHandFree(w->hand);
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
    for (int job = 0; job < JOBS; job++) {
        freeAnswer((Job)job, worker->answers[job]);
        free(worker->requests[job].own);
    }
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

const KdDb *kdWorkerDb(KdWorker *worker, KdPackage package)
{
    pthread_mutex_lock(&worker->lock);
    const KdDb *db = worker->opened ? worker->dbs[package] : NULL;
    pthread_mutex_unlock(&worker->lock);
    return db;
}

static uint32_t request(KdWorker *w, Job job, KdAsk ask, int number, const char *text, void *own)
{
    pthread_mutex_lock(&w->lock);
    Request *q = &w->requests[job];
    void *old_own = q->own;
    q->own = own;
    q->job = job;
    q->ticket = ++w->tickets;
    q->ask = ask;
    q->number = number;
    kdCopy(q->text, sizeof(q->text), text, strlen(text));
    w->waiting[job] = true;
    void *old = w->answers[job];
    w->answers[job] = NULL;
    if (job == JOB_SEARCH)
        atomic_store(&w->wanted, q->ticket);
    uint32_t ticket = q->ticket;
    pthread_cond_signal(&w->wake);
    pthread_mutex_unlock(&w->lock);
    freeAnswer(job, old);
    free(old_own);
    return ticket;
}

uint32_t kdWorkerSearch(KdWorker *worker, KdAsk ask, const char *text)
{
    return request(worker, JOB_SEARCH, ask, 0, text, NULL);
}

uint32_t kdWorkerDetail(KdWorker *worker, int entry, const char *lang)
{
    return request(worker, JOB_DETAIL, KD_ASK_JAPANESE, entry, lang ? lang : "", NULL);
}

uint32_t kdWorkerKanji(KdWorker *worker, uint32_t cp)
{
    return request(worker, JOB_KANJI, KD_ASK_JAPANESE, (int)cp, "", NULL);
}

uint32_t kdWorkerIndex(KdWorker *worker)
{
    return request(worker, JOB_INDEX, KD_ASK_JAPANESE, 0, "", NULL);
}

uint32_t kdWorkerReading(KdWorker *worker, const char *text)
{
    return request(worker, JOB_READING, KD_ASK_JAPANESE, 0, text, NULL);
}

uint32_t kdWorkerHand(KdWorker *worker, const KdInk *ink)
{
    KdInk *copy = malloc(sizeof(*copy));
    if (copy)
        *copy = *ink;
    return request(worker, JOB_HAND, KD_ASK_JAPANESE, 0, "", copy);
}

static void *take(KdWorker *w, Job job)
{
    pthread_mutex_lock(&w->lock);
    void *answer = w->answers[job];
    w->answers[job] = NULL;
    pthread_mutex_unlock(&w->lock);
    return answer;
}

KdResults *kdWorkerTakeResults(KdWorker *worker)
{
    return take(worker, JOB_SEARCH);
}

KdDetail *kdWorkerTakeDetail(KdWorker *worker)
{
    return take(worker, JOB_DETAIL);
}

KdKanjiPage *kdWorkerTakeKanji(KdWorker *worker)
{
    return take(worker, JOB_KANJI);
}

KdKanjiIndex *kdWorkerTakeIndex(KdWorker *worker)
{
    return take(worker, JOB_INDEX);
}

KdKanjiFound *kdWorkerTakeReading(KdWorker *worker)
{
    return take(worker, JOB_READING);
}

KdHandFound *kdWorkerTakeHand(KdWorker *worker)
{
    return take(worker, JOB_HAND);
}

uint32_t kdWorkerTask(KdWorker *worker, KdTask *task)
{
    return request(worker, JOB_TASK, KD_ASK_JAPANESE, 0, "", task);
}

KdTaskDone *kdWorkerTakeTask(KdWorker *worker)
{
    return take(worker, JOB_TASK);
}
