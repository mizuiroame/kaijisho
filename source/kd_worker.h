// The thread that has the databases: the screen asks it and takes the answers when they're ready, without
// waiting. A new search stops the one under way. To change the files, free the worker and make another.
#pragma once

#include "kd_entry.h"
#include "kd_hand.h"
#include "kd_kanji.h"
#include "kd_names.h"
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
    int jlpt;          // Estimated level, 0 for none.
    char kinds[KD_NAME_KINDS_MAX];  // A name's (hit.match KD_MATCH_NAME): its kinds' codes; gloss: its translations.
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

typedef struct {
    uint32_t ticket;
    bool found;
    KdKanji kanji;
    KdDrawing drawing;  // Without strokes: KanjiVG doesn't have it.
    KdEntry spanish;    // Its Spanish meanings, as a sense's glosses.
    KdRow *words;       // Written with it, the commonest first.
    int word_count;
} KdKanjiPage;

// What the Kanji screen needs, read once: it's all in memory after that.
typedef struct {
    uint32_t ticket;
    KdComponents components;
    KdKanjiInfo *kanji;  // All of them, by their number.
    int kanji_count;
} KdKanjiIndex;

typedef struct {
    uint32_t ticket;
    uint32_t found[KD_KANJI_HITS_MAX];
    int count;
} KdKanjiFound;

typedef struct {
    uint32_t ticket;
    uint32_t found[KD_HAND_HITS];
    int count;
} KdHandFound;

// Work of the app's own that uses SQLite (which has no locks: SQLITE_THREADSAFE=0), done on the worker's thread.
// The task is one block from malloc, its run first: the worker frees it after running it, or if another replaces it.
typedef struct KdTask {
    bool (*run)(struct KdTask *task);
} KdTask;

typedef struct {
    uint32_t ticket;
    bool ok;  // What run returned.
} KdTaskDone;

typedef struct KdWorker KdWorker;

// folder: where the databases are; file: names of each package in it (NULL or "" without it).
KdWorker *kdWorkerNew(const char *folder, const char *const files[KD_PACKAGES]);
void kdWorkerFree(KdWorker *worker);
// How each package opened; false until the thread has tried.
bool kdWorkerStatus(KdWorker *worker, KdDbStatus status[KD_PACKAGES]);
// The thread's databases, only for their tags and dates (they don't change). NULL until kdWorkerStatus is true.
const KdDb *kdWorkerDb(KdWorker *worker, KdPackage package);

// Each gives a ticket, that the answer has; an earlier one of its kind not answered yet is dropped.
uint32_t kdWorkerSearch(KdWorker *worker, KdAsk ask, const char *text);
// lang: the app's language, for the examples' sentences in it (kdExamplesLoad).
uint32_t kdWorkerDetail(KdWorker *worker, int entry, const char *lang);
uint32_t kdWorkerKanji(KdWorker *worker, uint32_t cp);
uint32_t kdWorkerIndex(KdWorker *worker);
uint32_t kdWorkerReading(KdWorker *worker, const char *text);  // Kanji by a reading in kana or romaji.
// What was written, copied. The first one takes longer: the drawings are read.
uint32_t kdWorkerHand(KdWorker *worker, const KdInk *ink);
// The answer to the last request of that kind, once; NULL while there's none.
KdResults *kdWorkerTakeResults(KdWorker *worker);
KdDetail *kdWorkerTakeDetail(KdWorker *worker);
KdKanjiPage *kdWorkerTakeKanji(KdWorker *worker);
KdKanjiIndex *kdWorkerTakeIndex(KdWorker *worker);
KdKanjiFound *kdWorkerTakeReading(KdWorker *worker);
KdHandFound *kdWorkerTakeHand(KdWorker *worker);
// The task's ticket; its KdTaskDone, freed with free(), comes from kdWorkerTakeTask. A task not started yet is
// replaced by the next one. NULL task: answered with ok false.
uint32_t kdWorkerTask(KdWorker *worker, KdTask *task);
KdTaskDone *kdWorkerTakeTask(KdWorker *worker);
void kdHandFoundFree(KdHandFound *found);
void kdResultsFree(KdResults *results);
void kdDetailFree(KdDetail *detail);
void kdKanjiPageFree(KdKanjiPage *page);
void kdKanjiIndexFree(KdKanjiIndex *index);
void kdKanjiFoundFree(KdKanjiFound *found);
