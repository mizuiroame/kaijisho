// A list of words kept in a text file: the favorites and the history. The newest goes first. A line has
// the word's number in JMdict, when it was added, and its head, reading and meaning as they were shown.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define WORD_PATH_MAX 600

typedef struct {
    int entry;
    int64_t when;  // Unix time.
    char head[96], reading[96], gloss[200];
} Word;

typedef struct {
    Word *items;
    int count, room, max;  // max: the oldest is dropped past it.
    char path[WORD_PATH_MAX];
} WordList;

void wordListInit(WordList *list, const char *path, int max);
void wordListFree(WordList *list);
// Reads the file (none: an empty list). False if it can't be read; bad lines are left out.
bool wordListLoad(WordList *list);
// Writes it whole to another name first, so a cut leaves the old one or the new one.
bool wordListSave(const WordList *list);
// The word's place, -1 if it isn't there.
int wordListFind(const WordList *list, int entry);
// Puts it first, where it already is or new. False without memory.
bool wordListAdd(WordList *list, const Word *word);
void wordListRemove(WordList *list, int index);
void wordListClear(WordList *list);
// Writes the words as a text file Anki imports (File > Import): a note for each, with the word, its reading
// and its meaning, tagged "kaijisho". order: the indexes in the order wanted, or NULL for the list's own.
// Written whole to another name first. False if it can't be written.
bool wordListExportAnki(const WordList *list, const int *order, int count, const char *path);
