// How long a proper-name search takes, and how much it reads, on the PC (the reads are the console's):
//     names_perf NAMES_DATABASE
// Each query's first search after opening the database (cold), then the average of the next ones (warm).
#include <stdio.h>
#include <time.h>

#include "kd_names.h"
#include "kd_vfs.h"

#define WARM_RUNS 50

static const char *const QUERIES[] = {
    "tanaka", "sato", "suzuki", "takahashi", "kato", "ito", "watanabe", "yamamoto", "nakamura", "kobayashi",
    "hiroshi", "akira", "yuki", "yumi", "sakura", "tokyo", "osaka", "kyoto", "hokkaido", "ono", "kazuko",
    "田中", "佐藤", "東京", "たなか", "ゆうこ",
};
#define QUERY_COUNT (int)(sizeof(QUERIES) / sizeof(QUERIES[0]))

static double nowMs(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e3 + (double)ts.tv_nsec / 1e6;
}

int main(int argc, char **argv)
{
    static KdName found[KD_NAMES_MAX];
    double cold_sum = 0, warm_sum = 0, worst = 0;
    unsigned long long reads_sum = 0, worst_reads = 0;
    if (argc < 2)
        return 2;
    for (int q = 0; q < QUERY_COUNT; q++) {
        KdDbStatus status;
        KdDb *db = kdDbOpen(argv[1], KD_PACKAGE_NAMES, &status);
        if (!db)
            return 3;
        KdVfsReads before = kdVfsReads();
        double start = nowMs();
        int count = kdNamesSearch(db, QUERIES[q], found, KD_NAMES_MAX);
        double cold = nowMs() - start;
        unsigned long long reads = kdVfsReads().reads - before.reads;
        start = nowMs();
        for (int i = 0; i < WARM_RUNS; i++)
            kdNamesSearch(db, QUERIES[q], found, KD_NAMES_MAX);
        double warm = (nowMs() - start) / WARM_RUNS;
        printf("%-10s %2d names, first %s; cold %.3f ms, %llu reads; warm %.3f ms\n", QUERIES[q], count,
               count > 0 ? found[0].head : "-", cold, reads, warm);
        cold_sum += cold;
        warm_sum += warm;
        reads_sum += reads;
        worst = cold > worst ? cold : worst;
        worst_reads = reads > worst_reads ? reads : worst_reads;
        kdDbClose(db);
    }
    printf("average: cold %.3f ms (worst %.3f), %.1f reads (worst %llu); warm %.3f ms\n", cold_sum / QUERY_COUNT,
           worst, (double)reads_sum / QUERY_COUNT, worst_reads, warm_sum / QUERY_COUNT);
    return 0;
}
