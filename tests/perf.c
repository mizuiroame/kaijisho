// Times on the PC and, above all, what each kind of search reads from the file with an empty cache: the
// console's SD is what will be slow, and the reads are the same there. perf FOLDER DATE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "kd_kanji.h"
#include "kd_search.h"
#include "kd_vfs.h"

#define PATH_SIZE 512
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define WARM_ROUNDS 20

typedef void (*Run)(KdDb *db, KdSearch *s, const char *text);

static KdHits g_hits;

static void japanese(KdDb *db, KdSearch *s, const char *text)
{
    kdSearchJapanese(s, db, text, &g_hits);
}

static void romaji(KdDb *db, KdSearch *s, const char *text)
{
    kdSearchRomaji(s, db, text, &g_hits);
}

static void gloss(KdDb *db, KdSearch *s, const char *text)
{
    (void)s;
    kdSearchGloss(db, text, &g_hits);
}

static void lookup(KdDb *db, KdSearch *s, const char *text)
{
    kdLookupAt(s, db, text, &g_hits);
}

// What the list on the screen adds to a search: reading each word.
static void withRows(KdDb *db, KdSearch *s, const char *text)
{
    kdSearchJapanese(s, db, text, &g_hits);
    for (int i = 0; i < g_hits.count; i++) {
        KdEntry e;
        if (kdEntryLoad(db, g_hits.items[i].entry, &e))
            kdEntryFree(&e);
    }
}

static void drawing(KdDb *db, KdSearch *s, const char *text)
{
    (void)s;
    KdKanji k;
    KdDrawing d;
    uint32_t cp = (uint32_t)strtoul(text, NULL, 16);
    if (kdKanjiLoad(db, cp, &k))
        kdKanjiFree(&k);
    if (kdDrawingLoad(db, cp, &d))
        kdDrawingFree(&d);
}

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e3 + (double)ts.tv_nsec / 1e6;
}

static void measure(const char *name, const char *path, KdPackage package, Run run, const char *const *texts,
                    size_t count)
{
    KdSearch *s = kdSearchNew();
    double cold = 0, worst_cold = 0, warm = 0;
    uint64_t reads = 0, bytes = 0, worst_reads = 0;
    for (size_t i = 0; i < count; i++) {
        KdDbStatus status;
        KdDb *db = kdDbOpen(path, package, &status);  // An empty SQLite cache; the PC's own has the file.
        if (!db)
            exit(1);
        KdVfsReads before = kdVfsReads();
        double start = now();
        run(db, s, texts[i]);
        double took = now() - start;
        KdVfsReads after = kdVfsReads();
        cold += took;
        worst_cold = took > worst_cold ? took : worst_cold;
        reads += after.reads - before.reads;
        bytes += after.bytes - before.bytes;
        worst_reads = after.reads - before.reads > worst_reads ? after.reads - before.reads : worst_reads;
        start = now();
        for (int r = 0; r < WARM_ROUNDS; r++)
            run(db, s, texts[i]);
        warm += (now() - start) / WARM_ROUNDS;
        kdDbClose(db);
    }
    double n = (double)count;
    printf("%-28s %7.2f %7.2f %7.2f %9.0f %9llu %9.0f\n", name, cold / n, worst_cold, warm / n, (double)reads / n,
           (unsigned long long)worst_reads, (double)bytes / n / 1024);
    kdSearchFree(s);
}

static void measureOpen(const char *path)
{
    KdVfsReads before = kdVfsReads();
    double start = now();
    KdDbStatus status;
    KdDb *db = kdDbOpen(path, KD_PACKAGE_CORE, &status);
    double took = now() - start;
    KdVfsReads after = kdVfsReads();
    printf("open: %.2f ms, %llu reads, %llu KB\n", took, (unsigned long long)(after.reads - before.reads),
           (unsigned long long)(after.bytes - before.bytes) / 1024);
    kdDbClose(db);
}

int main(int argc, char **argv)
{
    static const char *const EXACT[] = {"食べる", "学校", "せんせい", "日本語", "コンピューター", "美しい"};
    static const char *const INFLECTED[] = {"食べさせられたくなかった", "行かなければ", "勉強しています", "走っていた"};
    static const char *const SHORT[] = {"か", "し", "こう", "しょ", "食", "人"};
    static const char *const ROMAJI[] = {"taberu", "shinyou", "konnichiwa", "ka", "Tōkyō"};
    static const char *const ENGLISH[] = {"eat", "water", "beautiful", "person", "go", "look forward to", "of", "in"};
    static const char *const SPANISH[] = {"comer", "agua", "persona", "de", "la casa"};
    static const char *const PLACES[] = {"食べさせられた後で、みんなで学校へ行きました。", "日本語を勉強しています。ありがとう",
                                         "コーヒーを飲みながら本を読んでいた人は", "ああああああああああああああああああああああああ"};
    static const char *const KANJI[] = {"98DF", "9B31", "4E00"};
    char core[PATH_SIZE], spanish[PATH_SIZE];
    if (argc < 3)
        return 2;
    snprintf(core, sizeof(core), "%s/kd-core-%s.db", argv[1], argv[2]);
    snprintf(spanish, sizeof(spanish), "%s/kd-spanish-%s.db", argv[1], argv[2]);
    measureOpen(core);
    printf("%-28s %7s %7s %7s %9s %9s %9s\n", "", "cold ms", "worst", "warm ms", "reads", "worst", "KB");
    measure("exact and prefix", core, KD_PACKAGE_CORE, japanese, EXACT, COUNT(EXACT));
    measure("  with its list's words", core, KD_PACKAGE_CORE, withRows, EXACT, COUNT(EXACT));
    measure("conjugated", core, KD_PACKAGE_CORE, japanese, INFLECTED, COUNT(INFLECTED));
    measure("short prefix", core, KD_PACKAGE_CORE, japanese, SHORT, COUNT(SHORT));
    measure("  with its list's words", core, KD_PACKAGE_CORE, withRows, SHORT, COUNT(SHORT));
    measure("romaji", core, KD_PACKAGE_CORE, romaji, ROMAJI, COUNT(ROMAJI));
    measure("English", core, KD_PACKAGE_CORE, gloss, ENGLISH, COUNT(ENGLISH));
    measure("Spanish", spanish, KD_PACKAGE_SPANISH, gloss, SPANISH, COUNT(SPANISH));
    measure("word under the finger", core, KD_PACKAGE_CORE, lookup, PLACES, COUNT(PLACES));
    measure("kanji and its strokes", core, KD_PACKAGE_CORE, drawing, KANJI, COUNT(KANJI));
    return 0;
}
