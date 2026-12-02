// Writes a downloaded .zst to its database as it comes: the pieces are hashed (SHA-256, against GitHub's digest)
// and unpacked with zstd straight into <folder>/<name>.part. The database's size comes from the zstd frame's header:
// without it, or past DATA_UNPACKED_MAX, or past the room on the card, nothing more is written. Only a .part that
// is whole, matches the digest and opens as this version's database is kept; anything else is removed.
// Pure (no network), tested on the PC with made-up pieces.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    DATA_WRITE_OK,
    DATA_WRITE_CANT_WRITE,  // The card refused the file, or a write.
    DATA_WRITE_NO_SIZE,     // The frame doesn't say how big the database is.
    DATA_WRITE_TOO_BIG,     // Bigger than allowed, or than announced.
    DATA_WRITE_NO_ROOM,     // Not enough room on the card.
    DATA_WRITE_DAMAGED,     // Not zstd, or cut short.
    DATA_WRITE_CHECKSUM,    // Not the file GitHub has.
    DATA_WRITE_UNUSABLE,    // Not a database this version can use.
} DataWriteResult;

typedef struct DataWriter DataWriter;

// part: the path written ("…/kd2-core-20261201.db.part"), replaced if it's there. sha256: the digest expected, in
// lowercase hex; packed_size: the .zst's size; room: the bytes free on the card (-1 if unknown). NULL if the file
// can't be made.
DataWriter *dataWriterOpen(const char *part, const char *sha256, int64_t packed_size, int64_t room);
// Takes the next piece of the .zst. False once something is wrong (dataWriterFinish says what): stop sending.
bool dataWriterPut(DataWriter *w, const void *data, size_t size);
// The database's size, once the frame's header has come; 0 before.
int64_t dataWriterSize(const DataWriter *w);
// Ends it: the .part is kept only with DATA_WRITE_OK. w is freed.
DataWriteResult dataWriterFinish(DataWriter *w);
// Stops it (cancelled, or the download failed): the .part is removed. w is freed.
void dataWriterAbort(DataWriter *w);
