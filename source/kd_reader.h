// Reading a packed record (tools/kdb/codec.py) from a file that may be damaged: every size is checked
// against what's left, and after the first mistake everything read is 0 or empty.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct KdArena KdArena;

KdArena *kdArenaNew(void);
void kdArenaFree(KdArena *arena);
// Zeroed memory that lasts until kdArenaFree; NULL when there's none left.
void *kdArenaAlloc(KdArena *arena, size_t size);

typedef struct {
    const uint8_t *at, *end;
    KdArena *arena;
    bool bad;
} KdReader;

uint32_t kdReadNumber(KdReader *r);
int32_t kdReadSigned(KdReader *r);
// A count of items of at least one byte each: 0 when there can't be so many.
int kdReadCount(KdReader *r);
const char *kdReadText(KdReader *r);
// An array of count zeroed items; NULL (and r->bad) without memory. NULL for none.
void *kdReadArray(KdReader *r, int count, size_t item_size);
// Whether all was read without mistakes.
bool kdReadFinished(const KdReader *r);
