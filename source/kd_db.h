// A dictionary database (tools/build_db.py), opened only to read. SQLite is built without threads:
// every call on every database must come from one thread (kd_worker.c's).
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sqlite3.h"

#define KD_FORMAT 2                    // Another one in the file is refused.
#define KD_APPLICATION_ID 0x4B444943   // "KDIC"
#define KD_RECORD_MAX (1u << 20)       // Of an unpacked record.

// The flags of a form (tools/kdb/packages.py).
#define KD_FLAG_COMMON 1u
#define KD_FLAG_SEARCH_ONLY 2u
#define KD_FLAG_IRREGULAR 4u
#define KD_FLAG_V1 8u
#define KD_FLAG_V5 16u
#define KD_FLAG_VK 32u
#define KD_FLAG_VS 64u
#define KD_FLAG_VZ 128u
#define KD_FLAG_ADJ_I 256u
#define KD_FLAG_SURU_NOUN 512u
#define KD_FLAG_KATAKANA 1024u

typedef enum {
    KD_DB_OK,
    KD_DB_MISSING,
    KD_DB_DAMAGED,  // Not a database, or one that isn't whole.
    KD_DB_NEWER,    // Made for a newer KaiJisho.
    KD_DB_OLDER,    // Made for an older KaiJisho.
    KD_DB_OTHER,    // A database, but not this package.
} KdDbStatus;

typedef enum {
    KD_PACKAGE_CORE,
    KD_PACKAGE_EXAMPLES,
    KD_PACKAGE_SPANISH,
    KD_PACKAGE_NAMES,  // Proper names (JMnedict): optional, downloaded when wanted.
    KD_PACKAGES,
} KdPackage;

// The records that are packed with a dictionary of their own.
typedef enum {
    KD_RECORD_ENTRY,
    KD_RECORD_KANJI,
    KD_RECORD_STROKES,
    KD_RECORD_EXAMPLE,
    KD_RECORD_KANJI_ES,
    KD_RECORD_TRANSLATION,  // Optional: an examples file of 0.2.0 has none.
    KD_RECORDS,
} KdRecord;

// The statements, prepared the first time each is used.
typedef enum {
    KD_SQL_ENTRY,
    KD_SQL_FORM,
    KD_SQL_PREFIX_TOP,
    KD_SQL_PREFIX,
    KD_SQL_GLOSS,
    KD_SQL_KANJI,
    KD_SQL_KANJI_ALL,
    KD_SQL_KANJI_READING,
    KD_SQL_KANJI_WORD,
    KD_SQL_COMPONENTS,
    KD_SQL_STROKES,
    KD_SQL_STROKES_ALL,
    KD_SQL_EXAMPLES,
    KD_SQL_KANJI_ES,
    KD_SQL_TRANSLATION,
    KD_SQL_NAMES,
    KD_SQL_NAME_TYPES,
    KD_SQLS,
} KdSql;

typedef struct {
    char code[16];
    char name[96];
} KdTag;

typedef struct KdDb KdDb;

// NULL with the reason in status. date: the JMdict's it was made from, as 2026-12-01.
KdDb *kdDbOpen(const char *path, KdPackage package, KdDbStatus *status);
void kdDbClose(KdDb *db);
KdPackage kdDbPackage(const KdDb *db);
const char *kdDbDate(const KdDb *db);
// Whether an examples database has its sentences in other languages than English and Spanish.
bool kdDbHasTranslations(const KdDb *db);
// The tag of an entry's number ("v1", "Ichidan verb"); NULL if there's none.
const KdTag *kdDbTag(const KdDb *db, uint32_t id);

// The statement, reset and without values; NULL if it can't be prepared.
sqlite3_stmt *kdDbStatement(KdDb *db, KdSql sql);
// Unpacks column's record of a row. False if it's damaged. *out is the database's, until the next call.
bool kdDbUnpack(KdDb *db, KdRecord record, sqlite3_stmt *stmt, int column, const uint8_t **out, size_t *size);

// While set, queries stop (SQLITE_INTERRUPT) when stop(data) is true.
void kdDbSetStop(KdDb *db, bool (*stop)(void *data), void *data);
