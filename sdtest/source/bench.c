// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bench.h"

#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>

#include "kd_entry.h"
#include "kd_kanji.h"
#include "kd_search.h"
#include "kd_vfs.h"

#define OPENS 5
#define WARM_ROUNDS 10
#define LINE_SIZE 160
#define TEXTS_MAX 8
#define LIST_ROWS 12  // The words of a screen's list.

typedef struct {
    const BenchHost *host;
    const char *path;
    KdSearch *search;
    KdHits hits;
} Bench;

typedef void (*Run)(Bench *b, KdDb *db, const char *text);

typedef struct {
    const char *name;
    Run run;
    const char *texts[TEXTS_MAX];  // Up to the first NULL.
} Group;

// The sums of a group, and its worst.
typedef struct {
    int count;
    double cold, worst_cold, warm, worst_warm;
    uint64_t reads, worst_reads, bytes;
} Sums;

static void japanese(Bench *b, KdDb *db, const char *text)
{
    kdSearchJapanese(b->search, db, text, &b->hits);
}

static void english(Bench *b, KdDb *db, const char *text)
{
    kdSearchGloss(db, text, &b->hits);
}

static void romaji(Bench *b, KdDb *db, const char *text)
{
    kdSearchRomaji(b->search, db, text, &b->hits);
}

static void lookup(Bench *b, KdDb *db, const char *text)
{
    kdLookupAt(b->search, db, text, &b->hits);
}

static void readWords(Bench *b, KdDb *db, int max)
{
    for (int i = 0; i < b->hits.count && i < max; i++) {
        KdEntry e;
        if (kdEntryLoad(db, b->hits.items[i].entry, &e))
            kdEntryFree(&e);
    }
}

static void japaneseScreen(Bench *b, KdDb *db, const char *text)
{
    kdSearchJapanese(b->search, db, text, &b->hits);
    readWords(b, db, LIST_ROWS);
}

static void japaneseAll(Bench *b, KdDb *db, const char *text)
{
    kdSearchJapanese(b->search, db, text, &b->hits);
    readWords(b, db, KD_HITS_MAX);
}

static void kanjiAndStrokes(Bench *b, KdDb *db, const char *text)
{
    (void)b;
    uint32_t cp;
    kdDecode(text, 4, &cp);
    KdKanji k;
    KdDrawing d;
    if (kdKanjiLoad(db, cp, &k))
        kdKanjiFree(&k);
    if (kdDrawingLoad(db, cp, &d))
        kdDrawingFree(&d);
}

// Exact and prefix are one search of the app: exact's texts begin few words; short prefixes begin many.
static const Group GROUPS[] = {
    {"exact (kanji)", japanese, {"食べる", "学校", "日本語", "美しい", "勉強", "電車"}},
    {"exact (kana)", japanese, {"せんせい", "たべもの", "コンピューター", "ありがとう"}},
    {"conjugated", japanese, {"食べさせられたくなかった", "行かなければ", "勉強しています", "走っていた"}},
    {"prefix", japanese, {"べんき", "でんし", "たべ", "新し"}},
    {"short prefix", japanese, {"か", "し", "こう", "しょ", "食", "人"}},
    {"short prefix, 12 words", japaneseScreen, {"き", "す", "せい", "大", "日"}},
    {"short prefix, all words", japaneseAll, {"さ", "た", "かん", "本", "出"}},
    {"romaji", romaji, {"taberu", "shinyou", "konnichiwa", "kyou"}},
    {"English", english, {"eat", "water", "beautiful", "person", "look forward to", "school"}},
    {"English, common words", english, {"go", "of", "in", "make"}},
    {"word in a sentence", lookup, {"食べさせられた後で、みんなで学校へ", "コーヒーを飲みながら", "図書館で本を借りた"}},
    {"kanji and its strokes", kanjiAndStrokes, {"食", "鬱", "橋", "一"}},
};
#define GROUP_COUNT (sizeof(GROUPS) / sizeof(GROUPS[0]))

static void say(const Bench *b, const char *format, ...)
{
    char line[LINE_SIZE];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    b->host->line(line);
}

static const char *statusName(KdDbStatus status)
{
    static const char *const NAMES[] = {"ok", "missing", "damaged", "newer", "older", "another database"};
    return NAMES[status];
}

// Opens with an empty cache; NULL after saying why not.
static KdDb *openDb(Bench *b)
{
    KdDbStatus status;
    KdDb *db = kdDbOpen(b->path, KD_PACKAGE_CORE, &status);
    if (!db)
        say(b, "the database doesn't open: %s", statusName(status));
    return db;
}

static bool measureOpen(Bench *b)
{
    for (int i = 0; i < OPENS; i++) {
        KdVfsReads before = kdVfsReads();
        double start = b->host->now_ms();
        KdDb *db = openDb(b);
        double took = b->host->now_ms() - start;
        KdVfsReads after = kdVfsReads();
        if (!db)
            return false;
        kdDbClose(db);
        say(b, "open %d: %.2f ms, %llu reads, %llu KB", i + 1, took, (unsigned long long)(after.reads - before.reads),
            (unsigned long long)(after.bytes - before.bytes) / 1024);
        if (b->host->stop())
            return false;
    }
    return true;
}

static void add(Sums *s, double cold, double warm, KdVfsReads before, KdVfsReads after)
{
    uint64_t reads = after.reads - before.reads;
    s->count++;
    s->cold += cold;
    s->warm += warm;
    s->reads += reads;
    s->bytes += after.bytes - before.bytes;
    s->worst_cold = cold > s->worst_cold ? cold : s->worst_cold;
    s->worst_warm = warm > s->worst_warm ? warm : s->worst_warm;
    s->worst_reads = reads > s->worst_reads ? reads : s->worst_reads;
}

// One text: in a database just opened, then again and again in the same.
static bool measureText(Bench *b, Run run, const char *text, Sums *sums)
{
    KdDb *db = openDb(b);
    if (!db)
        return false;
    KdVfsReads before = kdVfsReads();
    double start = b->host->now_ms();
    run(b, db, text);
    double cold = b->host->now_ms() - start;
    KdVfsReads after = kdVfsReads();
    start = b->host->now_ms();
    for (int i = 0; i < WARM_ROUNDS; i++)
        run(b, db, text);
    double warm = (b->host->now_ms() - start) / WARM_ROUNDS;
    kdDbClose(db);
    add(sums, cold, warm, before, after);
    return true;
}

static bool measureGroup(Bench *b, const Group *g)
{
    Sums s = {.count = 0};
    for (int i = 0; i < TEXTS_MAX && g->texts[i]; i++) {
        if (b->host->stop() || !measureText(b, g->run, g->texts[i], &s))
            return false;
    }
    double n = s.count;
    say(b, "%-24s %7.2f %7.2f %7.2f %7.2f %5.0f %5llu %6.0f", g->name, s.cold / n, s.worst_cold, s.warm / n,
        s.worst_warm, (double)s.reads / n, (unsigned long long)s.worst_reads, (double)s.bytes / n / 1024);
    return true;
}

bool benchRun(const char *path, const BenchHost *host)
{
    static Bench b;
    struct stat st;
    b.host = host;
    b.path = path;
    b.search = kdSearchNew();
    if (!b.search)
        return false;
    say(&b, "database: %lld bytes", stat(path, &st) == 0 ? (long long)st.st_size : 0LL);
    bool good = measureOpen(&b);
    if (good)
        say(&b, "%-24s %7s %7s %7s %7s %5s %5s %6s", "", "cold ms", "worst", "warm ms", "worst", "reads", "worst",
            "KB");
    for (size_t i = 0; good && i < GROUP_COUNT; i++)
        good = measureGroup(&b, &GROUPS[i]);
    kdSearchFree(b.search);
    say(&b, good ? "finished" : "stopped");
    return good;
}
