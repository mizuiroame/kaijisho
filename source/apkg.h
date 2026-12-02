// An Anki deck file (.apkg) with some words, that KaiCards and Anki open: a zip with collection.anki2 (Anki's
// SQLite collection, schema 11) and an empty media list. One note type, "KaiJisho", with the fields Word,
// Reading and Meaning, and one card (the word; the reading and meaning on the back). Each note is tagged
// "kaijisho" and its guid is the word's number in JMdict, so opening a newer file doesn't repeat the notes.
// It uses SQLite: on the console, only on the worker's thread (kdWorkerTask).
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define APKG_DECK "KaiJisho"
#define APKG_TAG "kaijisho"
#define APKG_EXTENSION ".apkg"

typedef struct {
    int entry;  // In JMdict.
    const char *word, *reading, *meaning;  // As shown; reading "" when it's the word. Plain text, not HTML.
} ApkgNote;

// Anki's checksum of a note's first field: the first 8 hex digits of its SHA-1, without HTML.
int64_t apkgChecksum(const char *field);
// Writes the deck to path, which mustn't exist: to path ".new" first, then renamed. now_ms: the time, in ms
// since 1970, for the notes' and cards' ids. False if it can't be written (nothing is left then).
bool apkgWrite(const char *path, const ApkgNote *notes, int count, int64_t now_ms);
// A name in folder that's not taken: folder/base.apkg, else folder/base-2.apkg, -3... False past 999.
bool apkgFreeName(const char *folder, const char *base, char *out, size_t size);
