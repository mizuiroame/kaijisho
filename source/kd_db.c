// SPDX-License-Identifier: AGPL-3.0-or-later
#include "kd_db.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <zstd.h>

#include "kd_vfs.h"

#define TAGS_MAX 1024
#define ZDICT_MAX (1 << 20)
#define STOP_EVERY 1000  // SQLite's steps between two looks at whether to stop.
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

struct KdDb {
    sqlite3 *sql;
    KdPackage package;
    char date[16];
    KdTag *tags;
    int tag_count;
    sqlite3_stmt *statements[KD_SQLS];
    ZSTD_DCtx *zstd;
    ZSTD_DDict *dicts[KD_RECORDS];
    uint8_t *record;
    bool (*stop)(void *data);
    void *stop_data;
    bool translations;
};

static const char *const PACKAGE_NAMES[KD_PACKAGES] = {"core", "examples", "spanish", "names"};
static const char *const RECORD_NAMES[KD_RECORDS] = {"zdict_entry", "zdict_kanji", "zdict_strokes", "zdict_example",
                                                     "zdict_kanji_es", "zdict_translation"};
static const char *const CACHE_PRAGMA[KD_PACKAGES] = {"PRAGMA cache_size=-8192", "PRAGMA cache_size=-512",
                                                      "PRAGMA cache_size=-1024", "PRAGMA cache_size=-1024"};

static const char *const SQL[KD_SQLS] = {
    [KD_SQL_ENTRY] = "SELECT rank, body FROM entry WHERE id=?1",
    [KD_SQL_FORM] = "SELECT entry, flags, rank FROM form WHERE norm=?1 ORDER BY entry, kind",
    [KD_SQL_PREFIX_TOP] = "SELECT entry, flags, rank FROM prefix_top WHERE norm=?1 ORDER BY place",
    [KD_SQL_PREFIX] = "SELECT entry, flags, rank FROM form WHERE norm>=?1 AND norm<?2 AND flags&2=0 "
                      "ORDER BY rank, length(norm), norm, entry LIMIT ?3",
    [KD_SQL_GLOSS] = NULL,  // By package: see glossSql.
    [KD_SQL_KANJI] = "SELECT body FROM kanji WHERE cp=?1",
    [KD_SQL_KANJI_ALL] = "SELECT cp, body FROM kanji ORDER BY cp",
    [KD_SQL_KANJI_READING] = "SELECT cp, kind FROM kanji_reading WHERE norm=?1 ORDER BY kind, cp",
    [KD_SQL_KANJI_WORD] = "SELECT entry FROM kanji_word WHERE cp=?1 ORDER BY rank, entry LIMIT ?2",
    [KD_SQL_COMPONENTS] = "SELECT part, shape, strokes, members FROM component ORDER BY id",
    [KD_SQL_STROKES] = "SELECT body FROM strokes WHERE cp=?1",
    [KD_SQL_STROKES_ALL] = "SELECT cp, body FROM strokes ORDER BY cp",
    [KD_SQL_EXAMPLES] = "SELECT l.sense, l.word, e.body, l.example FROM example_entry l "
                        "JOIN example e ON e.id=l.example "
                        "WHERE l.entry=?1 ORDER BY l.sense, l.example LIMIT ?2",
    [KD_SQL_KANJI_ES] = "SELECT body FROM kanji_es WHERE cp=?1",
    [KD_SQL_TRANSLATION] = "SELECT body FROM translation WHERE example=?1 AND lang=?2",
    [KD_SQL_NAMES] = "SELECT n.id, n.head, n.reading, n.types, n.trans FROM name_form f JOIN name n ON n.id=f.name "
                     "WHERE f.norm=?1 ORDER BY f.name LIMIT ?2",  // f.name is n.id: the key's order, read no further.
    [KD_SQL_NAME_TYPES] = "SELECT id, code FROM name_type ORDER BY id",
};

static const char *glossSql(KdPackage package)
{
    return package == KD_PACKAGE_SPANISH
               ? "SELECT rowid FROM gloss_es WHERE gloss_es MATCH ?1 ORDER BY rowid LIMIT ?2"
               : "SELECT rowid FROM gloss_en WHERE gloss_en MATCH ?1 ORDER BY rowid LIMIT ?2";
}

static int onProgress(void *data)
{
    KdDb *db = data;
    return db->stop && db->stop(db->stop_data);
}

static int pragmaNumber(sqlite3 *sql, const char *pragma)
{
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(sql, pragma, -1, &stmt, NULL) != SQLITE_OK)
        return -1;
    int value = sqlite3_step(stmt) == SQLITE_ROW ? sqlite3_column_int(stmt, 0) : -1;
    sqlite3_finalize(stmt);
    return value;
}

// Calls use(db, row's value) with the value of key; false when there's none.
static bool withMeta(KdDb *db, const char *key, bool (*use)(KdDb *db, sqlite3_stmt *stmt, int extra), int extra)
{
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db->sql, "SELECT value FROM meta WHERE key=?1", -1, &stmt, NULL) != SQLITE_OK)
        return false;
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_STATIC);
    bool good = sqlite3_step(stmt) == SQLITE_ROW && use(db, stmt, extra);
    sqlite3_finalize(stmt);
    return good;
}

static bool usePackage(KdDb *db, sqlite3_stmt *stmt, int package)
{
    (void)db;
    const char *name = (const char *)sqlite3_column_text(stmt, 0);
    return name && strcmp(name, PACKAGE_NAMES[package]) == 0;
}

static bool useDate(KdDb *db, sqlite3_stmt *stmt, int unused)
{
    (void)unused;
    const char *date = (const char *)sqlite3_column_text(stmt, 0);
    if (!date || strlen(date) >= sizeof(db->date))
        return false;
    snprintf(db->date, sizeof(db->date), "%s", date);
    return true;
}

static bool useDict(KdDb *db, sqlite3_stmt *stmt, int record)
{
    const void *bytes = sqlite3_column_blob(stmt, 0);
    int size = sqlite3_column_bytes(stmt, 0);
    if (size == 0)
        return true;  // Too few records to train one.
    if (!bytes || size > ZDICT_MAX)
        return false;
    db->dicts[record] = ZSTD_createDDict(bytes, (size_t)size);
    return db->dicts[record] != NULL;
}

static bool loadTags(KdDb *db)
{
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db->sql, "SELECT id, code, name FROM tag ORDER BY id", -1, &stmt, NULL) != SQLITE_OK)
        return false;
    db->tags = calloc(TAGS_MAX, sizeof(KdTag));
    bool good = db->tags != NULL;
    int step = SQLITE_DONE;
    while (good && (step = sqlite3_step(stmt)) == SQLITE_ROW) {
        const char *code = (const char *)sqlite3_column_text(stmt, 1), *name = (const char *)sqlite3_column_text(stmt, 2);
        good = code && name && db->tag_count < TAGS_MAX && sqlite3_column_int(stmt, 0) == db->tag_count + 1;
        if (good) {
            KdTag *tag = &db->tags[db->tag_count++];
            snprintf(tag->code, sizeof(tag->code), "%s", code);
            snprintf(tag->name, sizeof(tag->name), "%s", name);
        }
    }
    sqlite3_finalize(stmt);
    return good && step == SQLITE_DONE && db->tag_count > 0;
}

static KdDbStatus check(KdDb *db)
{
    // The file can come from anywhere: its schema can't run functions, and damaged pages are noticed.
    sqlite3_db_config(db->sql, SQLITE_DBCONFIG_DEFENSIVE, 1, NULL);
    sqlite3_db_config(db->sql, SQLITE_DBCONFIG_TRUSTED_SCHEMA, 0, NULL);
    sqlite3_exec(db->sql, "PRAGMA cell_size_check=ON", NULL, NULL, NULL);
    sqlite3_exec(db->sql, CACHE_PRAGMA[db->package], NULL, NULL, NULL);
    int application = pragmaNumber(db->sql, "PRAGMA application_id");
    if (application < 0)
        return KD_DB_DAMAGED;
    if (application != KD_APPLICATION_ID)
        return KD_DB_OTHER;
    int format = pragmaNumber(db->sql, "PRAGMA user_version");
    if (format > KD_FORMAT)
        return KD_DB_NEWER;
    if (format < 1)
        return KD_DB_DAMAGED;
    if (format < KD_FORMAT)
        return KD_DB_OLDER;
    if (!withMeta(db, "package", usePackage, db->package))
        return KD_DB_OTHER;
    if (!withMeta(db, "jmdict_date", useDate, 0))
        return KD_DB_DAMAGED;
    static const unsigned RECORDS_OF[KD_PACKAGES] = {
        1u << KD_RECORD_ENTRY | 1u << KD_RECORD_KANJI | 1u << KD_RECORD_STROKES, 1u << KD_RECORD_EXAMPLE,
        1u << KD_RECORD_ENTRY | 1u << KD_RECORD_KANJI_ES, 0};
    for (int i = 0; i < KD_RECORDS; i++)
        if ((RECORDS_OF[db->package] & 1u << i) && !withMeta(db, RECORD_NAMES[i], useDict, i))
            return KD_DB_DAMAGED;
    // Only in the examples of KaiJisho 0.3.0 and later; without them, English and Spanish are still there.
    db->translations = db->package == KD_PACKAGE_EXAMPLES &&
                       withMeta(db, RECORD_NAMES[KD_RECORD_TRANSLATION], useDict, KD_RECORD_TRANSLATION);
    return db->package != KD_PACKAGE_CORE || loadTags(db) ? KD_DB_OK : KD_DB_DAMAGED;
}

KdDb *kdDbOpen(const char *path, KdPackage package, KdDbStatus *status)
{
    struct stat st;
    *status = KD_DB_MISSING;
    if (stat(path, &st) != 0)
        return NULL;
    *status = KD_DB_DAMAGED;
    KdDb *db = calloc(1, sizeof(*db));
    if (!db)
        return NULL;
    db->package = package;
    db->zstd = ZSTD_createDCtx();
    if (db->zstd && sqlite3_open_v2(path, &db->sql, SQLITE_OPEN_READONLY, KD_VFS_NAME) == SQLITE_OK)
        *status = check(db);
    if (*status != KD_DB_OK) {
        kdDbClose(db);
        return NULL;
    }
    sqlite3_progress_handler(db->sql, STOP_EVERY, onProgress, db);
    return db;
}

void kdDbClose(KdDb *db)
{
    if (!db)
        return;
    for (int i = 0; i < KD_SQLS; i++)
        sqlite3_finalize(db->statements[i]);
    sqlite3_close(db->sql);
    for (int i = 0; i < KD_RECORDS; i++)
        ZSTD_freeDDict(db->dicts[i]);
    ZSTD_freeDCtx(db->zstd);
    free(db->tags);
    free(db->record);
    free(db);
}

KdPackage kdDbPackage(const KdDb *db)
{
    return db->package;
}

const char *kdDbDate(const KdDb *db)
{
    return db->date;
}

bool kdDbHasTranslations(const KdDb *db)
{
    return db->translations;
}

const KdTag *kdDbTag(const KdDb *db, uint32_t id)
{
    return id >= 1 && id <= (uint32_t)db->tag_count ? &db->tags[id - 1] : NULL;
}

sqlite3_stmt *kdDbStatement(KdDb *db, KdSql sql)
{
    if (!db->statements[sql]) {
        const char *text = sql == KD_SQL_GLOSS ? glossSql(db->package) : SQL[sql];
        if (sqlite3_prepare_v3(db->sql, text, -1, SQLITE_PREPARE_PERSISTENT, &db->statements[sql], NULL) != SQLITE_OK)
            return NULL;
    }
    sqlite3_reset(db->statements[sql]);
    sqlite3_clear_bindings(db->statements[sql]);
    return db->statements[sql];
}

bool kdDbUnpack(KdDb *db, KdRecord record, sqlite3_stmt *stmt, int column, const uint8_t **out, size_t *size)
{
    const void *packed = sqlite3_column_blob(stmt, column);
    int packed_size = sqlite3_column_bytes(stmt, column);
    if (!packed || packed_size <= 0)
        return false;
    unsigned long long full = ZSTD_getFrameContentSize(packed, (size_t)packed_size);
    if (full == ZSTD_CONTENTSIZE_ERROR || full == ZSTD_CONTENTSIZE_UNKNOWN || full > KD_RECORD_MAX)
        return false;
    uint8_t *grown = realloc(db->record, full ? (size_t)full : 1);
    if (!grown)
        return false;
    db->record = grown;
    size_t got = ZSTD_decompress_usingDDict(db->zstd, grown, (size_t)full, packed, (size_t)packed_size,
                                            db->dicts[record]);
    if (ZSTD_isError(got) || got != full)
        return false;
    *out = grown;
    *size = got;
    return true;
}

void kdDbSetStop(KdDb *db, bool (*stop)(void *data), void *data)
{
    db->stop = stop;
    db->stop_data = data;
}
