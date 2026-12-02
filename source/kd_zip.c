// SPDX-License-Identifier: AGPL-3.0-or-later
// PKWARE's APPNOTE: a local header and the data for each entry, then the central directory and its end.
#include "kd_zip.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOCAL_HEADER 30
#define CENTRAL_HEADER 46
#define END_RECORD 22
#define VERSION 20       // 2.0: what reads stored entries.
#define UTF8_NAMES 0x0800
#define DOS_DATE 0x21    // 1980-01-01, the earliest: the entries' time isn't kept.

uint32_t zipCrc32(const void *data, size_t size)
{
    const uint8_t *bytes = data;
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < size; i++) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; bit++)
            crc = crc >> 1 ^ (0xedb88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

static uint8_t *put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
    return at + 2;
}

static uint8_t *put32(uint8_t *at, uint32_t value)
{
    return put16(put16(at, value & 0xffff), value >> 16);
}

// What the local and the central headers share, from "version needed" to the extra field's length.
static uint8_t *common(uint8_t *at, const ZipEntry *e, uint32_t crc)
{
    at = put16(put16(put16(at, VERSION), UTF8_NAMES), 0);  // Stored.
    at = put16(put16(at, 0), DOS_DATE);
    at = put32(put32(put32(at, crc), (uint32_t)e->size), (uint32_t)e->size);
    return put16(put16(at, (uint32_t)strlen(e->name)), 0);
}

static bool writeLocal(FILE *f, const ZipEntry *e, uint32_t crc)
{
    uint8_t header[LOCAL_HEADER];
    common(put32(header, 0x04034b50), e, crc);
    size_t name = strlen(e->name);
    return fwrite(header, 1, sizeof(header), f) == sizeof(header) && fwrite(e->name, 1, name, f) == name &&
           (e->size == 0 || fwrite(e->data, 1, e->size, f) == e->size);
}

static bool writeCentral(FILE *f, const ZipEntry *e, uint32_t crc, uint32_t offset)
{
    uint8_t header[CENTRAL_HEADER];
    uint8_t *at = common(put16(put32(header, 0x02014b50), VERSION), e, crc);
    at = put16(put16(put16(at, 0), 0), 0);  // Comment, disk, internal attributes.
    put32(put32(at, 0), offset);
    size_t name = strlen(e->name);
    return fwrite(header, 1, sizeof(header), f) == sizeof(header) && fwrite(e->name, 1, name, f) == name;
}

static bool writeEnd(FILE *f, int count, uint32_t central_size, uint32_t central_at)
{
    uint8_t end[END_RECORD];
    uint8_t *at = put16(put16(put32(end, 0x06054b50), 0), 0);
    at = put16(put16(at, (uint32_t)count), (uint32_t)count);
    put16(put32(put32(at, central_size), central_at), 0);
    return fwrite(end, 1, sizeof(end), f) == sizeof(end);
}

bool zipWrite(const char *path, const ZipEntry *entries, int count)
{
    size_t slots = (size_t)(count > 0 ? count : 1);
    uint32_t *crcs = calloc(slots, sizeof(*crcs)), *offsets = calloc(slots, sizeof(*offsets));
    FILE *f = crcs && offsets ? fopen(path, "wb") : NULL;
    bool good = f != NULL;
    uint32_t at = 0;
    for (int i = 0; good && i < count; i++) {
        crcs[i] = zipCrc32(entries[i].data, entries[i].size);
        offsets[i] = at;
        good = writeLocal(f, &entries[i], crcs[i]);
        at += (uint32_t)(LOCAL_HEADER + strlen(entries[i].name) + entries[i].size);
    }
    uint32_t central_at = at;
    for (int i = 0; good && i < count; i++) {
        good = writeCentral(f, &entries[i], crcs[i], offsets[i]);
        at += (uint32_t)(CENTRAL_HEADER + strlen(entries[i].name));
    }
    good = good && writeEnd(f, count, at - central_at, central_at) && !ferror(f);
    if (f)
        good = fclose(f) == 0 && good;
    free(crcs);
    free(offsets);
    return good;
}
