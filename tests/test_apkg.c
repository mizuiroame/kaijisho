// The favorites as an Anki deck (.apkg): SHA-1 for Anki's checksums, the stored zip, the collection inside it
// (read back with SQLite), the free names, and the worker's tasks that make it on the databases' thread.
// tests/apkg_check.py opens the same file with Python's zipfile and sqlite3, and with Anki itself.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "apkg.h"
#include "check.h"
#include "kd_sha1.h"
#include "kd_worker.h"
#include "kd_zip.h"
#include "sqlite3.h"

#define AP "apkg_test"
#define NOW_MS 1764680000000ll

static void hex(const uint8_t *bytes, int count, char *out)
{
    for (int i = 0; i < count; i++)
        snprintf(out + 2 * i, 3, "%02x", bytes[i]);
}

static void testSha1(void)
{
    static const struct {
        const char *text, *hex;
    } CASES[] = {
        {"", "da39a3ee5e6b4b0d3255bfef95601890afd80709"},
        {"abc", "a9993e364706816aba3e25717850c26c9cd0d89d"},
        {"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", "84983e441c3bd26ebaae4aa1f95129e5e54670f1"},
        {"The quick brown fox jumps over the lazy dog", "2fd4e1c67a2d28fced849ee1bb76e7391b93eb12"},
    };
    uint8_t digest[20];
    char text[41];
    for (size_t i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++) {
        kdSha1(CASES[i].text, strlen(CASES[i].text), digest);
        hex(digest, 20, text);
        CHECK(strcmp(text, CASES[i].hex) == 0);
    }
    char *million = malloc(1000000);
    if (million) {
        memset(million, 'a', 1000000);
        kdSha1(million, 1000000, digest);
        hex(digest, 20, text);
        CHECK(strcmp(text, "34aa973cd4c4daa4f61eeb2bdbad27316534016f") == 0);
        free(million);
    }
    CHECK(apkgChecksum("abc") == 0xa9993e36);
    CHECK(apkgChecksum("<b>abc</b>") == 0xa9993e36);  // Without its HTML, as Anki does.
    CHECK(apkgChecksum("食べる") == apkgChecksum("食べる") && apkgChecksum("食べる") != apkgChecksum("食べ物"));
}

static void testZip(void)
{
    CHECK(zipCrc32("", 0) == 0);
    CHECK(zipCrc32("123456789", 9) == 0xcbf43926);
    const ZipEntry entries[] = {{"a.txt", "hello", 5}, {"empty", "", 0}};
    CHECK(zipWrite(AP "/two.zip", entries, 2));
    struct stat st;
    CHECK(stat(AP "/two.zip", &st) == 0 && st.st_size == 2 * 30 + 5 + 5 + 5 + 2 * 46 + 5 + 5 + 22);  // Names twice, "hello" once.
    CHECK(!zipWrite(AP "/no/such/two.zip", entries, 2));
}

// The stored entry name in the zip's bytes, or NULL.
static const unsigned char *entry(const unsigned char *zip, long size, const char *name, uint32_t *length)
{
    for (long at = 0; at + 30 <= size && memcmp(zip + at, "PK\3\4", 4) == 0;) {
        uint32_t packed = zip[at + 18] | zip[at + 19] << 8 | zip[at + 20] << 16 | (uint32_t)zip[at + 21] << 24;
        int name_len = zip[at + 26] | zip[at + 27] << 8, extra = zip[at + 28] | zip[at + 29] << 8;
        const unsigned char *data = zip + at + 30 + name_len + extra;
        if ((size_t)name_len == strlen(name) && memcmp(zip + at + 30, name, (size_t)name_len) == 0) {
            *length = packed;
            return data;
        }
        at = (long)(data - zip) + (long)packed;
    }
    return NULL;
}

static unsigned char *readFile(const char *path, long *size)
{
    FILE *f = fopen(path, "rb");
    unsigned char *bytes = NULL;
    if (f && fseek(f, 0, SEEK_END) == 0 && (*size = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0 &&
        (bytes = malloc((size_t)*size)) && fread(bytes, 1, (size_t)*size, f) != (size_t)*size) {
        free(bytes);
        bytes = NULL;
    }
    if (f)
        fclose(f);
    return bytes;
}

static int count(sqlite3 *db, const char *sql)
{
    sqlite3_stmt *stmt = NULL;
    int n = -1;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK && sqlite3_step(stmt) == SQLITE_ROW)
        n = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    return n;
}

static bool hasRow(sqlite3 *db, const char *sql, const char *want)
{
    sqlite3_stmt *stmt = NULL;
    bool found = false;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK)
        while (!found && sqlite3_step(stmt) == SQLITE_ROW)
            found = strcmp((const char *)sqlite3_column_text(stmt, 0), want) == 0;
    sqlite3_finalize(stmt);
    return found;
}

// The collection inside, opened in memory as the importers do.
static void checkCollection(const char *path)
{
    long size = 0;
    uint32_t length = 0, media_length = 0;
    unsigned char *zip = readFile(path, &size);
    const unsigned char *data = zip ? entry(zip, size, "collection.anki2", &length) : NULL;
    const unsigned char *media = zip ? entry(zip, size, "media", &media_length) : NULL;
    CHECK(data && length > 0 && media && media_length == 2 && memcmp(media, "{}", 2) == 0);
    sqlite3 *db = NULL;
    unsigned char *copy = data ? sqlite3_malloc64(length) : NULL;
    if (copy && sqlite3_open(":memory:", &db) == SQLITE_OK) {
        memcpy(copy, data, length);
        CHECK(sqlite3_deserialize(db, "main", copy, length, length,
                                  SQLITE_DESERIALIZE_FREEONCLOSE | SQLITE_DESERIALIZE_READONLY) == SQLITE_OK);
        copy = NULL;
        CHECK(count(db, "SELECT ver FROM col") == 11 && count(db, "SELECT count(*) FROM notes") == 3);
        CHECK(count(db, "SELECT count(*) FROM cards") == 3 && count(db, "SELECT count(*) FROM revlog") == 0);
        CHECK(hasRow(db, "SELECT flds FROM notes", "食べる\x1fたべる\x1fto eat"));
        CHECK(hasRow(db, "SELECT flds FROM notes", "ラーメン\x1f\x1framen &lt;noodles&gt; &amp; soup"));
        CHECK(hasRow(db, "SELECT guid FROM notes", "kaijisho-1358280") && hasRow(db, "SELECT tags FROM notes", " kaijisho "));
        CHECK(count(db, "SELECT count(DISTINCT mid) FROM notes") == 1 && count(db, "SELECT count(*) FROM cards "
                                                                                    "WHERE type = 0 AND queue = 0") == 3);
        char sql[128];
        snprintf(sql, sizeof(sql), "SELECT count(*) FROM notes WHERE sfld = '食べる' AND csum = %lld",
                 (long long)apkgChecksum("食べる"));
        CHECK(count(db, sql) == 1);
        CHECK(hasRow(db, "SELECT json_extract(value, '$.name') FROM col, json_each(col.decks)", APKG_DECK));
        CHECK(hasRow(db, "SELECT json_extract(value, '$.name') FROM col, json_each(col.models)", "KaiJisho"));
        CHECK(count(db, "PRAGMA integrity_check") == 0);  // "ok" reads as 0.
    }
    sqlite3_free(copy);
    sqlite3_close(db);
    free(zip);
}

static const ApkgNote NOTES[] = {
    {1358280, "食べる", "たべる", "to eat"},
    {1225760, "ラーメン", "", "ramen <noodles> & soup"},
    {1000000, "日本", "にほん", "Japan"},
};

static void testWrite(void)
{
    CHECK(apkgWrite(AP "/words.apkg", NOTES, 3, NOW_MS) && access(AP "/words.apkg.new", F_OK) != 0);
    checkCollection(AP "/words.apkg");
    CHECK(!apkgWrite(AP "/words.apkg", NOTES, 3, NOW_MS));  // It's never written over.
    CHECK(!apkgWrite(AP "/no/such/words.apkg", NOTES, 3, NOW_MS) && access(AP "/no/such/words.apkg.new", F_OK) != 0);
    CHECK(apkgWrite(AP "/none.apkg", NOTES, 0, NOW_MS));
    char name[256];
    CHECK(apkgFreeName(AP, "favorites", name, sizeof(name)) && strcmp(name, AP "/favorites.apkg") == 0);
    CHECK(apkgWrite(name, NOTES, 1, NOW_MS));
    CHECK(apkgFreeName(AP, "favorites", name, sizeof(name)) && strcmp(name, AP "/favorites-2.apkg") == 0);
    CHECK(apkgWrite(name, NOTES, 1, NOW_MS));
    CHECK(apkgFreeName(AP, "favorites", name, sizeof(name)) && strcmp(name, AP "/favorites-3.apkg") == 0);
    CHECK(!apkgFreeName(AP, "favorites", name, 10));
}

typedef struct {
    KdTask task;
    bool answer;
} Probe;

static bool probeRun(KdTask *task)
{
    Probe *p = (Probe *)task;
    return p->answer;
}

static KdTaskDone *waitTask(KdWorker *w)
{
    KdTaskDone *done = NULL;
    struct timespec ts = {0, 1000000};
    for (int i = 0; i < 5000 && !(done = kdWorkerTakeTask(w)); i++)
        nanosleep(&ts, NULL);
    return done;
}

static void testTasks(void)
{
    const char *const NONE[KD_PACKAGES] = {NULL, NULL, NULL};
    KdWorker *w = kdWorkerNew(AP, NONE);
    CHECK(w != NULL);
    if (!w)
        return;
    Probe *p = calloc(1, sizeof(*p));
    p->task.run = probeRun;
    p->answer = true;
    uint32_t ticket = kdWorkerTask(w, &p->task);
    KdTaskDone *done = waitTask(w);
    CHECK(done && done->ticket == ticket && done->ok);
    free(done);
    ticket = kdWorkerTask(w, NULL);
    done = waitTask(w);
    CHECK(done && done->ticket == ticket && !done->ok);
    free(done);
    for (int i = 0; i < 50; i++) {  // Replaced ones are freed unrun; only the last is answered.
        p = calloc(1, sizeof(*p));
        p->task.run = probeRun;
        p->answer = i == 49;
        ticket = kdWorkerTask(w, &p->task);
    }
    done = waitTask(w);
    CHECK(done && done->ticket == ticket && done->ok);
    free(done);
    p = calloc(1, sizeof(*p));
    p->task.run = probeRun;
    kdWorkerTask(w, &p->task);
    kdWorkerFree(w);  // With one waiting: freed.
}

void testApkg(void)
{
    system("rm -rf " AP);
    mkdir(AP, 0755);
    testSha1();
    testZip();
    testWrite();
    testTasks();
}
