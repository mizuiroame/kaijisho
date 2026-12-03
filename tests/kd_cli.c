// The core from the command line, for test_real.py: each line of the input is a command and a text,
// separated by a tab; each answer is one line.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kd_kana.h"
#include "kd_kanji.h"
#include "kd_names.h"
#include "kd_search.h"
#include "kd_text.h"

#define LINE_SIZE 4096

typedef struct {
    KdDb *core, *spanish, *examples, *names;
    KdSearch *search;
} Cli;

static void printHits(const KdHits *hits)
{
    static const char MATCHES[] = "EIPG";
    for (int i = 0; i < hits->count; i++)
        printf("%s%d%c%d", i ? " " : "", hits->items[i].entry, MATCHES[hits->items[i].match], hits->items[i].matched);
    printf("%s\n", hits->stopped ? " STOPPED" : "");
}

static void deinflect(const char *text)
{
    static KdForms forms;
    char key[KD_WORD_MAX];
    kdNormalize(text, strlen(text), key);
    kdDeinflect(key, &forms);
    for (int i = 0; i < forms.count; i++) {
        uint8_t trace[KD_TRACE_MAX];
        int count = kdTrace(&forms, i, trace);
        printf("%s%s/%x/", i ? " " : "", forms.forms[i].text, forms.forms[i].conditions);
        for (int t = 0; t < count; t++)
            printf("%s%d", t ? "," : "", trace[t]);
    }
    printf("%s\n", forms.cut ? " CUT" : "");
}

static void romaji(const char *text)
{
    char out[KD_ROMAJI_MAX][KD_WORD_MAX];
    int count = kdRomajiToKana(text, out);
    for (int i = 0; i < count; i++)
        printf("%s%s", i ? " " : "", out[i]);
    printf("\n");
}

static void printTags(const Cli *c, KdNumbers tags)
{
    for (int i = 0; i < tags.count; i++) {
        const KdTag *tag = kdDbTag(c->core, tags.items[i]);
        printf("%s,", tag ? tag->code : "?");
    }
    printf("|");
}

static void entry(Cli *c, int id)
{
    KdEntry e;
    if (!kdEntryLoad(c->core, id, &e)) {
        printf("NONE\n");
        return;
    }
    for (int i = 0; i < e.kanji_count; i++)
        printf("%s%s|", e.kanji[i].text, e.kanji[i].common ? "*" : "");
    printf("/");
    for (int i = 0; i < e.kana_count; i++)
        printf("%s%s|", e.kana[i].text, e.kana[i].common ? "*" : "");
    for (int s = 0; s < e.sense_count; s++) {
        printf("/");
        printTags(c, e.senses[s].pos);
        printTags(c, e.senses[s].misc);
        for (int g = 0; g < e.senses[s].gloss_count; g++)
            printf("%s|", e.senses[s].glosses[g].text);
    }
    printf("\n");
    kdEntryFree(&e);
}

// What the first hits of a search are: head[reading].
static void heads(Cli *c, const KdHits *hits)
{
    for (int i = 0; i < hits->count && i < 10; i++) {
        KdEntry e;
        if (!kdEntryLoad(c->core, hits->items[i].entry, &e))
            continue;
        const char *head = kdEntryHead(c->core, &e), *reading = kdEntryReading(c->core, &e);
        printf("%s%s[%s]", i ? " " : "", head ? head : reading, reading);
        kdEntryFree(&e);
    }
    printf("\n");
}

// The proper names of a search (the names package, the third database): head[reading], the first 10.
static void properNames(Cli *c, const char *text)
{
    static KdName found[KD_NAMES_MAX];
    int count = c->names ? kdNamesSearch(c->names, text, found, KD_NAMES_MAX) : -1;
    for (int i = 0; i < count && i < 10; i++)
        printf("%s%s[%s]", i ? " " : "", found[i].head, found[i].reading[0] ? found[i].reading : found[i].head);
    printf("%s\n", count < 0 ? "FAILED" : "");
}

static void run(Cli *c, const char *command, const char *text)
{
    static KdHits hits;
    char key[KD_WORD_MAX];
    bool names = command[0] == '?';
    command += names;
    if (strcmp(command, "norm") == 0) {
        kdNormalize(text, strlen(text), key);
        printf("%s\n", key);
        return;
    }
    if (strcmp(command, "deinflect") == 0) {
        deinflect(text);
        return;
    }
    if (strcmp(command, "romaji") == 0) {
        romaji(text);
        return;
    }
    if (strcmp(command, "nm") == 0) {
        properNames(c, text);
        return;
    }
    if (strcmp(command, "entry") == 0) {
        entry(c, atoi(text));
        return;
    }
    if (strcmp(command, "ja") == 0)
        kdSearchJapanese(c->search, c->core, text, &hits);
    else if (strcmp(command, "ro") == 0)
        kdSearchRomaji(c->search, c->core, text, &hits);
    else if (strcmp(command, "en") == 0)
        kdSearchGloss(c->core, text, &hits);
    else if (strcmp(command, "es") == 0)
        kdSearchGloss(c->spanish, text, &hits);
    else
        kdLookupAt(c->search, c->core, text, &hits);
    if (names)
        heads(c, &hits);
    else
        printHits(&hits);
}

int main(int argc, char **argv)
{
    KdDbStatus status;
    Cli c = {.search = kdSearchNew()};
    if (argc < 3)
        return 2;
    c.core = kdDbOpen(argv[1], KD_PACKAGE_CORE, &status);
    c.spanish = kdDbOpen(argv[2], KD_PACKAGE_SPANISH, &status);
    c.names = argc > 3 ? kdDbOpen(argv[3], KD_PACKAGE_NAMES, &status) : NULL;
    if (!c.core || !c.spanish || !c.search || (argc > 3 && !c.names))
        return 3;
    char line[LINE_SIZE];
    while (fgets(line, sizeof(line), stdin)) {
        line[strcspn(line, "\n")] = 0;
        char *text = strchr(line, '\t');
        if (!text)
            return 4;
        *text++ = 0;
        run(&c, line, text);
    }
    kdDbClose(c.core);
    kdDbClose(c.spanish);
    kdDbClose(c.names);
    kdSearchFree(c.search);
    return 0;
}
