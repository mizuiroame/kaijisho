// The thread that has the databases: the screen asks it and takes the answers when they're ready, without
// waiting. A new search stops the one under way. To change the files, free the worker and make another.
#pragma once

#include "kd_entry.h"
#include "kd_search.h"

#define KD_PATH_MAX 512
#define KD_QUERY_MAX 512

typedef enum {
    KD_ASK_JAPANESE,  // Japanese letters or romaji.
    KD_ASK_ENGLISH,
    KD_ASK_SPANISH,
    KD_ASK_LOOKUP,    // The words that start the text.
} KdAsk;

typedef struct {
    KdHit hit;
    char head[96];     // As it's written: kanji, or kana when there's none or it's usual.
    char reading[96];  // Empty when head is the reading.
    char gloss[240];
} KdRow;

typedef struct {
    uint32_t ticket;
    KdAsk ask;
    KdRow *rows;
    int count;
    bool more;
    bool failed;  // The database couldn't be read.
} KdResults;

typedef struct {
    uint32_t ticket;
    bool found;
    KdEntry entry, spanish;  // spanish without senses: none, or the package isn't there.
    KdExamples examples;
} KdDetail;

typedef struct KdWorker KdWorker;

// folder: where the databases are; file: names of each package in it (NULL or "" without it).
KdWorker *kdWorkerNew(const char *folder, const char *const files[KD_PACKAGES]);
void kdWorkerFree(KdWorker *worker);
// How each package opened; false until the thread has tried.
bool kdWorkerStatus(KdWorker *worker, KdDbStatus status[KD_PACKAGES]);
// The thread's core database, only for its tags (they don't change). NULL until kdWorkerStatus is true.
const KdDb *kdWorkerCore(KdWorker *worker);

// Both give a ticket, that the answer has; an earlier one not answered yet is dropped.
uint32_t kdWorkerSearch(KdWorker *worker, KdAsk ask, const char *text);
uint32_t kdWorkerDetail(KdWorker *worker, int entry);
// The answer to the last request, once; NULL while there's none.
KdResults *kdWorkerTakeResults(KdWorker *worker);
KdDetail *kdWorkerTakeDetail(KdWorker *worker);
void kdResultsFree(KdResults *results);
void kdDetailFree(KdDetail *detail);
