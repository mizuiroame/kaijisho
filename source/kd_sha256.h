// SHA-256, for the dictionary files downloaded (checked against GitHub's digest). On the console it is libnx's,
// which uses the CPU's instructions for it; on the PC, a plain one (FIPS 180-4), for the tests.
#pragma once

#include <stddef.h>
#include <stdint.h>

#define KD_SHA256_HEX 65  // 64 hex digits and the NUL.

#ifdef __SWITCH__
#include <switch.h>
typedef struct {
    Sha256Context ctx;
} KdSha256;
#else
typedef struct {
    uint32_t state[8];
    uint64_t length;  // Bytes taken.
    uint8_t block[64];
    size_t used;      // Bytes in block.
} KdSha256;
#endif

void kdSha256Init(KdSha256 *s);
void kdSha256Update(KdSha256 *s, const void *data, size_t size);
// The digest in lowercase hex. s is done with.
void kdSha256Hex(KdSha256 *s, char out[KD_SHA256_HEX]);
