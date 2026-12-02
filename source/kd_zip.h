// A zip file with its entries stored as they are (no compression), as an .apkg is: what's written is small.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *name;  // ASCII, without folders.
    const void *data;
    size_t size;       // Under 4 GB: no zip64.
} ZipEntry;

uint32_t zipCrc32(const void *data, size_t size);
// Writes the file whole; false if it can't (it may be left half written: write to another name first).
bool zipWrite(const char *path, const ZipEntry *entries, int count);
