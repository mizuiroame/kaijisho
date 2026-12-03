// Proper names (JMnedict), the optional package: finding them (kd_names.c), as rows after a search's words
// (kd_worker.c), in a release and in the data folder (datarelease.c, kd_files.c). The fixture's names are
// make_fixture.py's, numbered the most used first: 田中/たなか (5000000, a surname), 東京 (5000001), 田中/たなか
// (5000002, a place and a surname), 角栄, 佐藤 (5000004), 栄作, 東京駅, 他中 (5000007), 田中角栄, 里 (5000009),
// 佐藤栄作, さくら (5000011), タナカ (5000012).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "check.h"
#include "datarelease.h"
#include "kd_files.h"
#include "kd_names.h"
#include "kd_worker.h"

#define NAMES_DB FIXTURES "/kd2-names-20261201.db"
#define SITE "https://github.com/mizuiroame/kaijisho/releases/download/v1.0.0/"
#define SHA "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define ASSET(name, size) \
    "{\"name\":\"" name "\",\"size\":" size ",\"digest\":\"sha256:" SHA "\",\"browser_download_url\":\"" SITE name "\"}"

static void testFind(void)
{
    KdDbStatus status;
    KdDb *db = kdDbOpen(NAMES_DB, KD_PACKAGE_NAMES, &status);
    CHECK(db && status == KD_DB_OK && strcmp(kdDbDate(db), "2026-12-01") == 0);
    KdName names[KD_NAMES_MAX];
    // The most used first: 田中 before 他中, as numbered by the converter.
    CHECK(kdNamesFind(db, "たなか", names, KD_NAMES_MAX) == 4);
    CHECK(names[0].id == 5000000 && !strcmp(names[0].head, "田中") && !strcmp(names[0].reading, "たなか"));
    CHECK(!strcmp(names[0].kinds, "surname") && !strcmp(names[0].trans, "Tanaka"));
    CHECK(names[1].id == 5000002 && !strcmp(names[1].kinds, "place,surname") && !strcmp(names[1].trans, "Tanaka; Denchuu"));
    CHECK(!strcmp(names[2].head, "他中") && !strcmp(names[3].head, "タナカ") && !names[3].reading[0]);
    CHECK(kdNamesFind(db, "たなか", names, 1) == 1 && names[0].id == 5000000);
    CHECK(kdNamesFind(db, "さくら", names, KD_NAMES_MAX) == 1 && !strcmp(names[0].head, "さくら") && !names[0].reading[0]);
    CHECK(!strcmp(names[0].kinds, "fem,given"));
    CHECK(kdNamesFind(db, "東亰", names, KD_NAMES_MAX) == 1 && !strcmp(names[0].head, "東京"));
    CHECK(kdNamesFind(db, "たべる", names, KD_NAMES_MAX) == 0);
    // As typed: Japanese (katakana too) and romaji, each name once.
    CHECK(kdNamesSearch(db, "サクラ", names, KD_NAMES_MAX) == 1 && names[0].id == 5000011);
    CHECK(kdNamesSearch(db, "tanaka", names, KD_NAMES_MAX) == 4 && names[0].id == 5000000 && names[1].id == 5000002);
    CHECK(kdNamesSearch(db, "toukyou", names, KD_NAMES_MAX) == 1 && kdNamesSearch(db, "田中", names, 1) == 1);
    // Romaji names without their long vowels ("Sato", "Tokyo"), and of all the readings, the most used first.
    CHECK(kdNamesSearch(db, "tokyo", names, KD_NAMES_MAX) == 1 && !strcmp(names[0].head, "東京"));
    CHECK(kdNamesSearch(db, "Tokyo", names, KD_NAMES_MAX) == 1 && !strcmp(names[0].head, "東京"));
    CHECK(kdNamesSearch(db, "sato", names, KD_NAMES_MAX) == 2 && !strcmp(names[0].head, "佐藤") && !strcmp(names[1].head, "里"));
    CHECK(kdNamesSearch(db, "sato", names, 1) == 1 && !strcmp(names[0].head, "佐藤"));
    CHECK(kdNamesSearch(db, "satou", names, KD_NAMES_MAX) == 1 && !strcmp(names[0].head, "佐藤"));
    CHECK(kdNamesSearch(db, "satō", names, KD_NAMES_MAX) == 1 && !strcmp(names[0].head, "佐藤"));
    CHECK(kdNamesSearch(db, "kakuei", names, KD_NAMES_MAX) == 1 && !strcmp(names[0].head, "角栄"));
    CHECK(kdNamesSearch(db, "oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo",
                        names, KD_NAMES_MAX) == 0);
    CHECK(kdNamesSearch(db, "tototototototototototototototototototototototototototototototototototototototototototototo",
                        names, KD_NAMES_MAX) == 0);
    CHECK(kdNamesSearch(db, "house!", names, KD_NAMES_MAX) == 0 && kdNamesSearch(db, "", names, KD_NAMES_MAX) == 0);
    CHECK(kdNamesSearch(NULL, "tanaka", names, KD_NAMES_MAX) == -1);
    kdDbClose(db);
    CHECK(!kdDbOpen(FIXTURES "/kd2-core-20261201.db", KD_PACKAGE_NAMES, &status) && status == KD_DB_OTHER);
}

// The names of a key come in the index's order, numbered the most used first: SQLite reads only the first ones
// instead of every name of a common reading (あきら has 262) to sort them.
static void testFindReadsOnlyTheFirst(void)
{
    KdDbStatus status;
    KdDb *db = kdDbOpen(NAMES_DB, KD_PACKAGE_NAMES, &status);
    sqlite3_stmt *names = db ? kdDbStatement(db, KD_SQL_NAMES) : NULL, *plan = NULL;
    char sql[512];
    snprintf(sql, sizeof(sql), "EXPLAIN QUERY PLAN %s", names ? sqlite3_sql(names) : "");
    CHECK(names && sqlite3_prepare_v2(sqlite3_db_handle(names), sql, -1, &plan, NULL) == SQLITE_OK);
    int steps = 0;
    bool sorted = false;
    while (plan && sqlite3_step(plan) == SQLITE_ROW) {
        const char *detail = (const char *)sqlite3_column_text(plan, 3);
        sorted |= detail && strstr(detail, "TEMP B-TREE") != NULL;
        steps++;
    }
    CHECK(steps > 0 && !sorted);
    sqlite3_finalize(plan);
    kdDbClose(db);
}

static KdResults *search(KdWorker *w, KdAsk ask, const char *text)
{
    kdWorkerSearch(w, ask, text);
    KdResults *r = NULL;
    struct timespec ts = {0, 1000000};
    for (int i = 0; i < 5000 && !(r = kdWorkerTakeResults(w)); i++)
        nanosleep(&ts, NULL);
    return r;
}

static int nameRows(const KdResults *r)
{
    int count = 0;
    for (int i = 0; r && i < r->count; i++)
        count += r->rows[i].hit.match == KD_MATCH_NAME;
    return count;
}

static void testWorkerNames(void)
{
    const char *const FILES[KD_PACKAGES] = {"kd2-core-20261201.db", NULL, NULL, "kd2-names-20261201.db"};
    KdWorker *w = kdWorkerNew(FIXTURES, FILES);
    KdDbStatus status[KD_PACKAGES];
    while (w && !kdWorkerStatus(w, status))
        nanosleep(&(struct timespec){0, 1000000}, NULL);
    CHECK(w && status[KD_PACKAGE_NAMES] == KD_DB_OK && status[KD_PACKAGE_EXAMPLES] == KD_DB_MISSING);
    if (!w)
        return;
    KdResults *r = search(w, KD_ASK_JAPANESE, "tanaka");
    CHECK(r && !r->failed && nameRows(r) == 4 && r->rows[r->count - 1].hit.entry == 5000012);
    CHECK(r && !strcmp(r->rows[r->count - 4].head, "田中") && !strcmp(r->rows[r->count - 4].kinds, "surname"));
    CHECK(r && !strcmp(r->rows[r->count - 4].gloss, "Tanaka"));
    kdResultsFree(r);
    r = search(w, KD_ASK_JAPANESE, "たべる");  // Words first, then no names.
    CHECK(r && r->count > 0 && r->rows[0].hit.match != KD_MATCH_NAME && nameRows(r) == 0);
    kdResultsFree(r);
    r = search(w, KD_ASK_ENGLISH, "tanaka");  // A meaning: never names.
    CHECK(r && nameRows(r) == 0);
    kdResultsFree(r);
    kdWorkerFree(w);
    const char *const WITHOUT[KD_PACKAGES] = {"kd2-core-20261201.db", NULL, NULL, NULL};
    w = kdWorkerNew(FIXTURES, WITHOUT);
    r = w ? search(w, KD_ASK_JAPANESE, "tanaka") : NULL;
    CHECK(r && !r->failed && nameRows(r) == 0);  // Optional: searching works without them.
    kdResultsFree(r);
    kdWorkerFree(w);
}

static void testReleaseNames(void)
{
    DataRelease r;
    CHECK(dataReadRelease("{\"tag_name\":\"v1.0.0\",\"assets\":[" ASSET("kd2-core-20261215.db.zst", "30000000") ","
                          ASSET("kd2-names-20261210.db.zst", "20000000") "]}", "kaijisho", &r));
    CHECK(!strcmp(r.assets[KD_PACKAGE_NAMES].name, "kd2-names-20261210.db.zst") && r.assets[KD_PACKAGE_SPANISH].name[0] == 0);
    char none[DATA_PACKAGES][DATA_DATE_SIZE] = {""}, asked[DATA_PACKAGES][DATA_DATE_SIZE] = {"20261215"};
    char installed[DATA_PACKAGES][DATA_DATE_SIZE] = {"20261215", "", "", "20261201"};
    bool want[DATA_PACKAGES];
    CHECK(dataWanted(&r, none, want) == 30000000 && want[KD_PACKAGE_CORE] && !want[KD_PACKAGE_NAMES]);  // Optional.
    snprintf(asked[KD_PACKAGE_NAMES], DATA_DATE_SIZE, "%s", DATA_GET_NEW);
    CHECK(dataWanted(&r, asked, want) == 20000000 && !want[KD_PACKAGE_CORE] && want[KD_PACKAGE_NAMES]);
    CHECK(dataWanted(&r, installed, want) == 20000000 && want[KD_PACKAGE_NAMES]);  // There: kept up to date.
    int format;
    KdPackage package;
    char date[DATA_DATE_SIZE];
    CHECK(dataAssetName("kd2-names-20261210.db.zst", &format, &package, date) && package == KD_PACKAGE_NAMES);
    dataInstalledDate("kd2-names-20261210.db", date);
    CHECK(!strcmp(date, "20261210"));
}

static void touch(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (f)
        fclose(f);
}

static void testFilesNames(void)
{
    char names[KD_PACKAGES][KD_FILE_NAME_MAX];
    CHECK(kdFilesFind(FIXTURES, names) && !strcmp(names[KD_PACKAGE_NAMES], "kd2-names-20261201.db"));
    system("rm -rf names_test");
    mkdir("names_test", 0755);
    touch("names_test/kd2-names-20261101.db");
    touch("names_test/kd2-core-20261101.db");
    touch("names_test/kd2-names-20261210.db.part");
    CHECK(kdFilesInstall("names_test", "kd2-names-20261210.db"));
    CHECK(access("names_test/kd2-names-20261210.db", F_OK) == 0 && access("names_test/kd2-names-20261101.db", F_OK) != 0);
    CHECK(access("names_test/kd2-core-20261101.db", F_OK) == 0);  // Another package's: kept.
}

void testProperNames(void)
{
    testFind();
    testFindReadsOnlyTheFirst();
    testWorkerNames();
    testReleaseNames();
    testFilesNames();
}
