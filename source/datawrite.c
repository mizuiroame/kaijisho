// SPDX-License-Identifier: AGPL-3.0-or-later
#include "datawrite.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <zstd.h>

#include "datarelease.h"
#include "kd_files.h"
#include "kd_sha256.h"

#define PATH_SIZE 1024
#define OUT_SIZE (256 * 1024)  // Unpacked bytes written at a time.
#define HEADER_MAX 18          // A zstd frame header's largest size (ZSTD_FRAMEHEADERSIZE_MAX, not in the stable API).

struct DataWriter {
    FILE *file;
    char part[PATH_SIZE];
    char expected[KD_SHA256_HEX];
    KdSha256 sha;
    ZSTD_DCtx *zstd;
    int64_t packed_size, packed;  // Announced, and come so far.
    int64_t room;
    unsigned char header[HEADER_MAX];
    size_t header_used;
    int64_t size, written;  // The database's: from the frame's header (0 until then), and written so far.
    bool frame_done;
    DataWriteResult error;
    unsigned char out[OUT_SIZE];
};

// Makes the folder part goes in, if it isn't there; only that last folder (its parent must exist).
static void makeFolderOf(const char *part)
{
    char folder[PATH_SIZE];
    const char *slash = strrchr(part, '/');
    if (!slash || slash == part || slash[-1] == ':' || (size_t)(slash - part) >= sizeof(folder))
        return;
    snprintf(folder, sizeof(folder), "%.*s", (int)(slash - part), part);
    mkdir(folder, 0777);  // Fails harmlessly if it exists; fopen tells if it still can't be written.
}

DataWriter *dataWriterOpen(const char *part, const char *sha256, int64_t packed_size, int64_t room)
{
    if (!part || !sha256 || strlen(part) >= PATH_SIZE || strlen(sha256) != KD_SHA256_HEX - 1 || packed_size <= 0)
        return NULL;
    DataWriter *w = calloc(1, sizeof(*w));
    if (!w)
        return NULL;
    makeFolderOf(part);  // A new install has no data folder yet.
    remove(part);  // Left by a download that stopped.
    w->file = fopen(part, "wb");
    w->zstd = ZSTD_createDCtx();
    if (!w->file || !w->zstd) {
        if (w->file) {
            fclose(w->file);
            remove(part);
        }
        ZSTD_freeDCtx(w->zstd);
        free(w);
        return NULL;
    }
    snprintf(w->part, sizeof(w->part), "%s", part);
    snprintf(w->expected, sizeof(w->expected), "%s", sha256);
    w->packed_size = packed_size;
    w->room = room;
    kdSha256Init(&w->sha);
    return w;
}

// Reads the frame's header from the first bytes: the database's size, or why it can't be taken.
static void readHeader(DataWriter *w, const unsigned char *data, size_t size)
{
    size_t take = sizeof(w->header) - w->header_used < size ? sizeof(w->header) - w->header_used : size;
    memcpy(w->header + w->header_used, data, take);
    w->header_used += take;
    // Only the stable API: an error while the header is still coming in means "more is needed".
    unsigned long long size_in_header = ZSTD_getFrameContentSize(w->header, w->header_used);
    if (size_in_header == ZSTD_CONTENTSIZE_ERROR) {
        if (w->header_used == sizeof(w->header))
            w->error = DATA_WRITE_DAMAGED;  // Not a zstd frame.
    } else if (size_in_header == ZSTD_CONTENTSIZE_UNKNOWN || size_in_header == 0) {
        w->error = DATA_WRITE_NO_SIZE;
    } else if (size_in_header > (unsigned long long)DATA_UNPACKED_MAX) {
        w->error = DATA_WRITE_TOO_BIG;
    } else if (w->room >= 0 && size_in_header > (unsigned long long)w->room) {
        w->error = DATA_WRITE_NO_ROOM;
    } else {
        w->size = (int64_t)size_in_header;
    }
}

// Unpacks a piece and writes what comes out.
static void unpack(DataWriter *w, const void *data, size_t size)
{
    ZSTD_inBuffer in = {data, size, 0};
    ZSTD_outBuffer out = {w->out, sizeof(w->out), 0};
    do {
        if (w->frame_done) {  // Anything after the database's frame is too much.
            if (in.pos < in.size)
                w->error = DATA_WRITE_TOO_BIG;
            return;
        }
        out.pos = 0;
        size_t r = ZSTD_decompressStream(w->zstd, &out, &in);
        if (ZSTD_isError(r)) {
            w->error = DATA_WRITE_DAMAGED;
            return;
        }
        if (out.pos && (w->size == 0 || w->written + (int64_t)out.pos > w->size)) {
            w->error = w->size == 0 ? DATA_WRITE_NO_SIZE : DATA_WRITE_TOO_BIG;
            return;
        }
        if (out.pos && fwrite(w->out, 1, out.pos, w->file) != out.pos) {
            w->error = DATA_WRITE_CANT_WRITE;
            return;
        }
        w->written += (int64_t)out.pos;
        w->frame_done = r == 0;
    } while (in.pos < in.size || out.pos == out.size);
}

bool dataWriterPut(DataWriter *w, const void *data, size_t size)
{
    if (w->error)
        return false;
    if ((int64_t)size > w->packed_size - w->packed) {
        w->error = DATA_WRITE_TOO_BIG;
        return false;
    }
    w->packed += (int64_t)size;
    kdSha256Update(&w->sha, data, size);
    if (w->size == 0)
        readHeader(w, data, size);
    if (!w->error && size)
        unpack(w, data, size);
    return w->error == DATA_WRITE_OK;
}

int64_t dataWriterSize(const DataWriter *w)
{
    return w->size;
}

static void freeWriter(DataWriter *w)
{
    ZSTD_freeDCtx(w->zstd);
    free(w);
}

void dataWriterAbort(DataWriter *w)
{
    if (!w)
        return;
    fclose(w->file);
    remove(w->part);
    freeWriter(w);
}

DataWriteResult dataWriterFinish(DataWriter *w)
{
    DataWriteResult result = w->error;
    if (!result && (w->packed != w->packed_size || !w->frame_done || w->written != w->size))
        result = DATA_WRITE_DAMAGED;
    char got[KD_SHA256_HEX];
    kdSha256Hex(&w->sha, got);
    if (!result && strcmp(got, w->expected) != 0)
        result = DATA_WRITE_CHECKSUM;
    bool closed = fclose(w->file) == 0;
    if (!result && !closed)
        result = DATA_WRITE_CANT_WRITE;
    if (!result && !kdFileUsable(w->part))  // Opened again only now that it's closed (console-open-files).
        result = DATA_WRITE_UNUSABLE;
    if (result)
        remove(w->part);
    freeWriter(w);
    return result;
}
