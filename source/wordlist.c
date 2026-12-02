// SPDX-License-Identifier: AGPL-3.0-or-later
#include "wordlist.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kd_text.h"

#define LINE_SIZE 1024
#define FIELDS 5
#define NEW_SUFFIX ".new"
#define FIRST_LINE "# KaiJisho's list of words\n"

void wordListInit(WordList *list, const char *path, int max)
{
    memset(list, 0, sizeof(*list));
    list->max = max;
    kdCopy(list->path, sizeof(list->path) - sizeof(NEW_SUFFIX), path, strlen(path));
}

void wordListFree(WordList *list)
{
    free(list->items);
    list->items = NULL;
    list->count = list->room = 0;
}

static bool makeRoom(WordList *list)
{
    if (list->count < list->room)
        return true;
    int room = list->room ? list->room * 2 : 64;
    Word *grown = realloc(list->items, (size_t)room * sizeof(*grown));
    if (!grown)
        return false;
    list->items = grown;
    list->room = room;
    return true;
}

static void copyField(char *out, size_t size, const char *text)
{
    kdCopy(out, size, text, strlen(text));
}

// A line of the file; false when it isn't a word.
static bool parseLine(char *line, Word *out)
{
    char *fields[FIELDS], *at = line;
    line[strcspn(line, "\r\n")] = 0;
    for (int i = 0; i < FIELDS; i++) {
        fields[i] = strsep(&at, "\t");
        if (!fields[i])
            return false;
    }
    char *end;
    long entry = strtol(fields[0], &end, 10);
    if (end == fields[0] || *end || entry <= 0 || entry > INT32_MAX || !fields[2][0])
        return false;
    memset(out, 0, sizeof(*out));
    out->entry = (int)entry;
    out->when = strtoll(fields[1], NULL, 10);
    copyField(out->head, sizeof(out->head), fields[2]);
    copyField(out->reading, sizeof(out->reading), fields[3]);
    copyField(out->gloss, sizeof(out->gloss), fields[4]);
    return true;
}

static void newPath(const WordList *list, char *out, size_t size)
{
    size_t used = kdCopy(out, size - sizeof(NEW_SUFFIX), list->path, strlen(list->path));
    memcpy(out + used, NEW_SUFFIX, sizeof(NEW_SUFFIX));
}

bool wordListLoad(WordList *list)
{
    char line[LINE_SIZE], path[WORD_PATH_MAX];
    list->count = 0;
    FILE *f = fopen(list->path, "r");
    if (!f && errno == ENOENT) {  // Cut between dropping the old file and naming the new one.
        newPath(list, path, sizeof(path));
        f = fopen(path, "r");
        if (!f)
            return errno == ENOENT;
    }
    if (!f)
        return false;
    Word word;
    while (list->count < list->max && fgets(line, sizeof(line), f))
        if (line[0] != '#' && parseLine(line, &word) && wordListFind(list, word.entry) < 0) {
            if (!makeRoom(list))
                break;
            list->items[list->count++] = word;
        }
    bool good = !ferror(f);
    fclose(f);
    return good;
}

// Text without what separates the file's fields.
static void writeField(FILE *f, const char *text, char end)
{
    for (; *text; text++)
        fputc(*text == '\t' || *text == '\n' || *text == '\r' ? ' ' : *text, f);
    fputc(end, f);
}

bool wordListSave(const WordList *list)
{
    char path[WORD_PATH_MAX];
    newPath(list, path, sizeof(path));
    FILE *f = fopen(path, "w");
    if (!f)
        return false;
    fputs(FIRST_LINE, f);
    for (int i = 0; i < list->count; i++) {
        const Word *w = &list->items[i];
        fprintf(f, "%d\t%lld\t", w->entry, (long long)w->when);
        writeField(f, w->head, '\t');
        writeField(f, w->reading, '\t');
        writeField(f, w->gloss, '\n');
    }
    bool good = fflush(f) == 0 && !ferror(f) && fsync(fileno(f)) == 0;
    good = fclose(f) == 0 && good;
    if (!good)
        return false;
    remove(list->path);
    return rename(path, list->path) == 0;
}

int wordListFind(const WordList *list, int entry)
{
    for (int i = 0; i < list->count; i++)
        if (list->items[i].entry == entry)
            return i;
    return -1;
}

bool wordListAdd(WordList *list, const Word *word)
{
    Word copy = *word;  // It may be one of the list's.
    int at = wordListFind(list, copy.entry);
    if (at >= 0)
        wordListRemove(list, at);
    if (list->count >= list->max)
        list->count = list->max - 1;
    if (!makeRoom(list))
        return false;
    memmove(&list->items[1], list->items, (size_t)list->count * sizeof(Word));
    list->items[0] = copy;
    list->count++;
    return true;
}

void wordListRemove(WordList *list, int index)
{
    if (index < 0 || index >= list->count)
        return;
    memmove(&list->items[index], &list->items[index + 1], (size_t)(list->count - index - 1) * sizeof(Word));
    list->count--;
}

void wordListClear(WordList *list)
{
    list->count = 0;
}

// Anki's header lines (Anki 2.1.55 and later); older ones take the lines that follow as they are.
static const char ANKI_HEADER[] = "#separator:tab\n#html:false\n#tags:kaijisho\n#columns:Word\tReading\tMeaning\n";

bool wordListExportAnki(const WordList *list, const int *order, int count, const char *path)
{
    char fresh[WORD_PATH_MAX + sizeof(NEW_SUFFIX)];
    snprintf(fresh, sizeof(fresh), "%s" NEW_SUFFIX, path);
    FILE *f = fopen(fresh, "w");
    if (!f)
        return false;
    fputs(ANKI_HEADER, f);
    for (int i = 0; i < count; i++) {
        int at = order ? order[i] : i;
        if (at < 0 || at >= list->count)
            continue;
        const Word *w = &list->items[at];  // Its fields have no tabs nor line breaks: the list's file has none.
        fprintf(f, "%s\t%s\t%s\n", w->head, strcmp(w->reading, w->head) ? w->reading : "", w->gloss);
    }
    bool good = !ferror(f);
    good = fclose(f) == 0 && good;
    if (good) {
        remove(path);
        good = rename(fresh, path) == 0;
    }
    if (!good)
        remove(fresh);
    return good;
}
