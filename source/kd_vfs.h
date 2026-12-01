// SQLite's files on the console, from KaiCards (kvfs.c): a small VFS over plain
// open/read/write/lseek instead of SQLite's own Unix layer. SQLite is built with
// SQLITE_OS_OTHER, so this VFS is the only one, on the PC tests too. There are no
// locks: one thread has all the databases. A file opened only to read is taken as
// immutable: no locks, no journal.
#pragma once

#include <stdint.h>

#define KD_VFS_NAME "kaidictionary"

// Registers the VFS as SQLite's default (sqlite3_os_init calls it).
int kdVfsRegister(void);

// What was read from files since the start, for the measures.
typedef struct {
    uint64_t reads, bytes;
} KdVfsReads;

KdVfsReads kdVfsReads(void);
