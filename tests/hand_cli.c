// The recognizer from the command line, for test_hand.py. Each line of the input: strokes separated by ";", their
// points by " ", each "x,y". Each line of the output: the characters found, as hexadecimal numbers, best first.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "kd_hand.h"

#define LINE_SIZE (1 << 16)

static double nowMs(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e3 + (double)ts.tv_nsec / 1e6;
}

static void readInk(char *line, KdInk *ink)
{
    ink->count = 0;
    char *strokes = NULL, *points = NULL;
    for (char *s = strtok_r(line, ";\n", &strokes); s; s = strtok_r(NULL, ";\n", &strokes)) {
        bool first = true;
        for (char *p = strtok_r(s, " ", &points); p; p = strtok_r(NULL, " ", &points)) {
            float x, y;
            if (sscanf(p, "%f,%f", &x, &y) != 2)
                continue;
            if (first && !kdInkBegin(ink, x, y))
                return;
            kdInkAdd(ink, x, y, 0.5f);
            first = false;
        }
    }
}

int main(int argc, char **argv)
{
    static KdInk ink;
    static char line[LINE_SIZE];
    KdDbStatus status;
    KdDb *core = argc > 1 ? kdDbOpen(argv[1], KD_PACKAGE_CORE, &status) : NULL;
    if (!core)
        return 2;
    int infos_count = 0;
    KdKanjiInfo *infos = kdKanjiInfos(core, &infos_count);
    double start = nowMs();
    KdHand *hand = kdHandNew(core, infos, infos_count);
    fprintf(stderr, "templates: %d in %.0f ms\n", hand ? kdHandCount(hand) : 0, nowMs() - start);
    if (!hand)
        return 3;
    double total = 0, worst = 0;
    int count = 0;
    while (fgets(line, sizeof(line), stdin)) {
        KdHandHit hits[KD_HAND_HITS];
        readInk(line, &ink);
        start = nowMs();
        int n = kdHandRecognize(hand, &ink, hits);
        double took = nowMs() - start;
        total += took;
        worst = took > worst ? took : worst;
        count++;
        for (int i = 0; i < n; i++)
            printf("%s%x", i ? " " : "", hits[i].cp);
        printf("\n");
    }
    if (count)
        fprintf(stderr, "recognized: %d, %.2f ms each, %.2f the worst\n", count, total / count, worst);
    kdHandFree(hand);
    free(infos);
    kdDbClose(core);
    return 0;
}
