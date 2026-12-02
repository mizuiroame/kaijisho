// SHA-1, only for what Anki keeps of each note (its first field's checksum): not for anything that must be secure.
#pragma once

#include <stddef.h>
#include <stdint.h>

void kdSha1(const void *data, size_t size, uint8_t out[20]);
