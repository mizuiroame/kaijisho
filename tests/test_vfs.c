// kd_vfs.c: SQLite's files, with the failures a card can give (the calls are wrapped by the linker).
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "kd_vfs.h"
#include "sqlite3.h"

#define FILE_NAME "vfs_test.bin"

// What the next calls do: nothing, or fail with errno once (or always, with FAIL_ALWAYS).
typedef enum { CALL_READ, CALL_WRITE, CALL_LSEEK, CALL_FSYNC, CALL_FTRUNCATE, CALL_FSTAT, CALLS } Call;
static int g_fail[CALLS];      // errno to give, 0 for none.
static bool g_interrupted;     // The next read or write is interrupted once.
static size_t g_most;          // Bytes a read or write moves at most; 0 for all.
static bool g_end;             // Reads find the end.

ssize_t __real_read(int fd, void *buf, size_t size);
ssize_t __real_write(int fd, const void *buf, size_t size);
off_t __real_lseek(int fd, off_t at, int whence);
int __real_fsync(int fd);
int __real_ftruncate(int fd, off_t size);
int __real_fstat(int fd, struct stat *st);

static bool fails(Call call)
{
    if (!g_fail[call])
        return false;
    errno = g_fail[call];
    return true;
}

static bool interrupted(void)
{
    if (!g_interrupted)
        return false;
    g_interrupted = false;
    errno = EINTR;
    return true;
}

ssize_t __wrap_read(int fd, void *buf, size_t size)
{
    if (interrupted() || fails(CALL_READ))
        return -1;
    return g_end ? 0 : __real_read(fd, buf, g_most && g_most < size ? g_most : size);
}

ssize_t __wrap_write(int fd, const void *buf, size_t size)
{
    if (interrupted() || fails(CALL_WRITE))
        return -1;
    return __real_write(fd, buf, g_most && g_most < size ? g_most : size);
}

off_t __wrap_lseek(int fd, off_t at, int whence)
{
    return fails(CALL_LSEEK) ? -1 : __real_lseek(fd, at, whence);
}

int __wrap_fsync(int fd)
{
    return fails(CALL_FSYNC) ? -1 : __real_fsync(fd);
}

int __wrap_ftruncate(int fd, off_t size)
{
    return fails(CALL_FTRUNCATE) ? -1 : __real_ftruncate(fd, size);
}

int __wrap_fstat(int fd, struct stat *st)
{
    return fails(CALL_FSTAT) ? -1 : __real_fstat(fd, st);
}

static sqlite3_file *openFile(const char *name, int flags, int *result)
{
    sqlite3_vfs *vfs = sqlite3_vfs_find(KD_VFS_NAME);
    sqlite3_file *f = calloc(1, (size_t)vfs->szOsFile);
    int out_flags;
    *result = vfs->xOpen(vfs, name, f, flags, &out_flags);
    return f;
}

static void testReading(sqlite3_file *f)
{
    char buf[8];
    const sqlite3_io_methods *io = f->pMethods;
    CHECK(io->xRead(f, buf, 4, 1) == SQLITE_OK && memcmp(buf, "bcde", 4) == 0);
    CHECK(io->xRead(f, buf, 8, 4) == SQLITE_IOERR_SHORT_READ && memcmp(buf, "ef\0\0\0\0\0\0", 8) == 0);
    CHECK(io->xRead(f, buf, 4, 100) == SQLITE_IOERR_SHORT_READ && buf[0] == 0);
    CHECK(io->xRead(f, buf, 0, 100) == SQLITE_OK);
    g_interrupted = true;
    g_most = 1;
    CHECK(io->xRead(f, buf, 6, 0) == SQLITE_OK && memcmp(buf, "abcdef", 6) == 0);
    g_most = 0;
    g_end = true;  // The file got shorter under us.
    CHECK(io->xRead(f, buf, 6, 0) == SQLITE_IOERR_SHORT_READ && buf[0] == 0);
    g_end = false;
    g_fail[CALL_READ] = EIO;
    CHECK(io->xRead(f, buf, 6, 0) == SQLITE_IOERR_READ);
    g_fail[CALL_READ] = 0;
    g_fail[CALL_LSEEK] = EIO;
    CHECK(io->xRead(f, buf, 6, 0) == SQLITE_IOERR_READ);
    CHECK(io->xWrite(f, "x", 1, 0) == SQLITE_IOERR_WRITE);
    g_fail[CALL_LSEEK] = 0;
}

static void testWriting(sqlite3_file *f)
{
    sqlite3_int64 size;
    const sqlite3_io_methods *io = f->pMethods;
    CHECK(io->xWrite(f, "abcd", 4, 0) == SQLITE_OK && io->xFileSize(f, &size) == SQLITE_OK && size == 4);
    g_interrupted = true;
    g_most = 1;
    CHECK(io->xWrite(f, "cdef", 4, 2) == SQLITE_OK && io->xFileSize(f, &size) == SQLITE_OK && size == 6);
    g_most = 0;
    g_fail[CALL_WRITE] = ENOSPC;
    CHECK(io->xWrite(f, "x", 1, 0) == SQLITE_FULL);
    g_fail[CALL_WRITE] = EIO;
    CHECK(io->xWrite(f, "x", 1, 0) == SQLITE_IOERR_WRITE);
    g_fail[CALL_WRITE] = 0;
    CHECK(io->xSync(f, SQLITE_SYNC_NORMAL) == SQLITE_OK);
    g_fail[CALL_FSYNC] = EIO;
    CHECK(io->xSync(f, SQLITE_SYNC_NORMAL) == SQLITE_IOERR_FSYNC);
    g_fail[CALL_FSYNC] = 0;
    g_fail[CALL_FSTAT] = EIO;
    CHECK(io->xFileSize(f, &size) == SQLITE_IOERR_FSTAT);
    g_fail[CALL_FSTAT] = 0;
}

static void testTruncating(sqlite3_file *f)
{
    char buf[4];
    const sqlite3_io_methods *io = f->pMethods;
    g_fail[CALL_FTRUNCATE] = EIO;
    CHECK(io->xTruncate(f, 2) == SQLITE_IOERR_TRUNCATE);
    g_fail[CALL_FTRUNCATE] = 0;
    CHECK(io->xTruncate(f, 2) == SQLITE_OK && io->xRead(f, buf, 4, 0) == SQLITE_IOERR_SHORT_READ && buf[2] == 0);
}

static void testOpening(void)
{
    int result, there;
    sqlite3_vfs *vfs = sqlite3_vfs_find(KD_VFS_NAME);
    char name[700];
    memset(name, 'a', sizeof(name) - 1);
    name[sizeof(name) - 1] = 0;
    free(openFile(name, SQLITE_OPEN_READONLY, &result));
    CHECK(result == SQLITE_CANTOPEN);
    free(openFile(NULL, SQLITE_OPEN_READWRITE, &result));
    CHECK(result == SQLITE_CANTOPEN);
    free(openFile("no/such/file", SQLITE_OPEN_READONLY, &result));
    CHECK(result == SQLITE_CANTOPEN);
    g_fail[CALL_FSTAT] = EIO;
    free(openFile(FILE_NAME, SQLITE_OPEN_READONLY, &result));
    CHECK(result == SQLITE_CANTOPEN);
    g_fail[CALL_FSTAT] = 0;
    free(openFile(FILE_NAME, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_EXCLUSIVE, &result));
    CHECK(result == SQLITE_CANTOPEN);  // It's there.
    sqlite3_file *f = openFile(FILE_NAME, SQLITE_OPEN_READONLY, &result);
    CHECK(result == SQLITE_OK && (f->pMethods->xDeviceCharacteristics(f) & SQLITE_IOCAP_IMMUTABLE));
    CHECK(f->pMethods->xFileControl(f, 9999, NULL) == SQLITE_NOTFOUND);
    f->pMethods->xClose(f);
    free(f);
    CHECK(vfs->xAccess(vfs, FILE_NAME, SQLITE_ACCESS_EXISTS, &there) == SQLITE_OK && there);
    CHECK(vfs->xDelete(vfs, FILE_NAME, 0) == SQLITE_OK && vfs->xDelete(vfs, FILE_NAME, 0) == SQLITE_OK);
    CHECK(vfs->xAccess(vfs, FILE_NAME, SQLITE_ACCESS_EXISTS, &there) == SQLITE_OK && !there);
    CHECK(vfs->xDelete(vfs, "fixtures", 0) == SQLITE_IOERR_DELETE);  // A folder that isn't empty.
    CHECK(vfs->xFullPathname(vfs, "abc", 3, name) == SQLITE_CANTOPEN);
    CHECK(vfs->xFullPathname(vfs, "abc", 4, name) == SQLITE_OK && strcmp(name, "abc") == 0);
}

static void testSystem(void)
{
    sqlite3_vfs *vfs = sqlite3_vfs_find(KD_VFS_NAME);
    char bytes[16] = "";
    double day = 0;
    CHECK(vfs->xRandomness(vfs, sizeof(bytes), bytes) == (int)sizeof(bytes));
    CHECK(vfs->xSleep(vfs, 1000) == 1000);
    CHECK(vfs->xCurrentTime(vfs, &day) == SQLITE_OK && day > 2460000);  // After 2023.
    vfs->xGetLastError(vfs, (int)sizeof(bytes), bytes);
    CHECK(bytes[0] == 0);
}

static int exec(sqlite3 *db, const char *sql)
{
    return sqlite3_exec(db, sql, NULL, NULL, NULL);
}

// A database written through it: a commit that fails half way leaves the old contents.
static void testDatabase(void)
{
    sqlite3 *db;
    remove(FILE_NAME);
    CHECK(sqlite3_open_v2(FILE_NAME, &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, KD_VFS_NAME) == SQLITE_OK);
    CHECK(exec(db, "CREATE TABLE t(a); INSERT INTO t VALUES(1)") == SQLITE_OK);
    CHECK(exec(db, "BEGIN; UPDATE t SET a=2") == SQLITE_OK);
    g_fail[CALL_FSYNC] = EIO;
    CHECK(exec(db, "COMMIT") != SQLITE_OK);
    g_fail[CALL_FSYNC] = 0;
    sqlite3_close(db);
    CHECK(sqlite3_open_v2(FILE_NAME, &db, SQLITE_OPEN_READWRITE, KD_VFS_NAME) == SQLITE_OK);
    sqlite3_stmt *stmt;
    CHECK(sqlite3_prepare_v2(db, "SELECT a FROM t", -1, &stmt, NULL) == SQLITE_OK);
    CHECK(sqlite3_step(stmt) == SQLITE_ROW && sqlite3_column_int(stmt, 0) == 1);
    sqlite3_finalize(stmt);
    CHECK(exec(db, "PRAGMA integrity_check") == SQLITE_OK);
    sqlite3_close(db);
    remove(FILE_NAME);
}

void testVfs(void)
{
    int result;
    sqlite3_initialize();
    sqlite3_file *f = openFile(FILE_NAME, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, &result);
    CHECK(result == SQLITE_OK && f->pMethods->xDeviceCharacteristics(f) == 0 && f->pMethods->xSectorSize(f) == 4096);
    KdVfsReads before = kdVfsReads();
    testWriting(f);
    testReading(f);
    testTruncating(f);
    CHECK(kdVfsReads().reads > before.reads);
    f->pMethods->xClose(f);
    free(f);
    testOpening();
    f = openFile("vfs_gone.bin", SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_DELETEONCLOSE, &result);
    CHECK(result == SQLITE_OK && f->pMethods->xClose(f) == SQLITE_OK && access("vfs_gone.bin", F_OK) != 0);
    free(f);
    testSystem();
    testDatabase();
}
