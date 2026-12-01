// SPDX-License-Identifier: AGPL-3.0-or-later
#include "kd_reader.h"

#include <stdlib.h>
#include <string.h>

#define BLOCK_SIZE 4096
#define ALIGNMENT sizeof(void *)

typedef struct Block {
    struct Block *next;
    size_t used, size;
    _Alignas(void *) unsigned char bytes[];
} Block;

struct KdArena {
    Block *blocks;
};

KdArena *kdArenaNew(void)
{
    return calloc(1, sizeof(KdArena));
}

void kdArenaFree(KdArena *arena)
{
    if (!arena)
        return;
    for (Block *block = arena->blocks; block;) {
        Block *next = block->next;
        free(block);
        block = next;
    }
    free(arena);
}

void *kdArenaAlloc(KdArena *arena, size_t size)
{
    size = (size + ALIGNMENT - 1) / ALIGNMENT * ALIGNMENT;
    Block *block = arena->blocks;
    if (!block || block->size - block->used < size) {
        size_t wanted = size > BLOCK_SIZE ? size : BLOCK_SIZE;
        block = calloc(1, sizeof(Block) + wanted);
        if (!block)
            return NULL;
        block->size = wanted;
        block->next = arena->blocks;
        arena->blocks = block;
    }
    void *out = block->bytes + block->used;
    block->used += size;
    return out;
}

uint32_t kdReadNumber(KdReader *r)
{
    uint32_t value = 0;
    for (int shift = 0; shift < 32 && !r->bad; shift += 7) {
        if (r->at >= r->end)
            break;
        uint8_t byte = *r->at++;
        if (shift == 28 && byte > 0x0F)
            break;
        value |= (uint32_t)(byte & 0x7F) << shift;
        if (byte < 0x80)
            return value;
    }
    r->bad = true;
    return 0;
}

int32_t kdReadSigned(KdReader *r)
{
    uint32_t value = kdReadNumber(r);
    return (int32_t)(value >> 1 ^ (0u - (value & 1)));
}

int kdReadCount(KdReader *r)
{
    uint32_t count = kdReadNumber(r);
    if (count > (size_t)(r->end - r->at)) {
        r->bad = true;
        return 0;
    }
    return (int)count;
}

const char *kdReadText(KdReader *r)
{
    int size = kdReadCount(r);
    char *out = r->bad ? NULL : kdArenaAlloc(r->arena, (size_t)size + 1);
    if (!out) {
        r->bad = true;
        return "";
    }
    memcpy(out, r->at, (size_t)size);
    r->at += size;
    return out;
}

void *kdReadArray(KdReader *r, int count, size_t item_size)
{
    if (count <= 0 || r->bad)
        return NULL;
    void *out = kdArenaAlloc(r->arena, (size_t)count * item_size);
    if (!out)
        r->bad = true;
    return out;
}

bool kdReadFinished(const KdReader *r)
{
    return !r->bad && r->at == r->end;
}
