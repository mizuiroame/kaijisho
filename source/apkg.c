// SPDX-License-Identifier: AGPL-3.0-or-later
// The collection is made in memory (no file through KaiJisho's VFS) and its bytes go in the zip: the same tables
// and JSON as genanki's (github.com/kerrickstaley/genanki), which desktop Anki, AnkiDroid and KaiCards all open.
#include "apkg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kd_sha1.h"
#include "kd_zip.h"
#include "sqlite3.h"

#define MODEL_ID 1764680001ll  // Fixed: a newer file's notes go to the same note type and deck.
#define DECK_ID 1764680002ll
#define NEW_SUFFIX ".new"
#define FIELD_SEPARATOR "\x1f"
#define NAMES_MAX 999

static const char SCHEMA[] =
    "CREATE TABLE col (id integer primary key, crt integer not null, mod integer not null, scm integer not null,"
    " ver integer not null, dty integer not null, usn integer not null, ls integer not null, conf text not null,"
    " models text not null, decks text not null, dconf text not null, tags text not null);"
    "CREATE TABLE notes (id integer primary key, guid text not null, mid integer not null, mod integer not null,"
    " usn integer not null, tags text not null, flds text not null, sfld integer not null, csum integer not null,"
    " flags integer not null, data text not null);"
    "CREATE TABLE cards (id integer primary key, nid integer not null, did integer not null, ord integer not null,"
    " mod integer not null, usn integer not null, type integer not null, queue integer not null, due integer not null,"
    " ivl integer not null, factor integer not null, reps integer not null, lapses integer not null,"
    " left integer not null, odue integer not null, odid integer not null, flags integer not null, data text not null);"
    "CREATE TABLE revlog (id integer primary key, cid integer not null, usn integer not null, ease integer not null,"
    " ivl integer not null, lastIvl integer not null, factor integer not null, time integer not null,"
    " type integer not null);"
    "CREATE TABLE graves (usn integer not null, oid integer not null, type integer not null);"
    "CREATE INDEX ix_notes_usn on notes (usn); CREATE INDEX ix_cards_usn on cards (usn);"
    "CREATE INDEX ix_revlog_usn on revlog (usn); CREATE INDEX ix_cards_nid on cards (nid);"
    "CREATE INDEX ix_cards_sched on cards (did, queue, due); CREATE INDEX ix_revlog_cid on revlog (cid);"
    "CREATE INDEX ix_notes_csum on notes (csum);";

static const char FIELD[] = "{\"name\":\"%s\",\"ord\":%d,\"sticky\":false,\"rtl\":false,\"font\":\"Arial\",\"size\":20,"
                            "\"media\":[]}";
static const char MODEL[] =
    "{\"%lld\":{\"id\":%lld,\"name\":\"KaiJisho\",\"type\":0,\"mod\":%lld,\"usn\":-1,\"sortf\":0,\"did\":%lld,"
    "\"tmpls\":[{\"name\":\"Word\",\"ord\":0,\"qfmt\":\"<div class=word>{{Word}}</div>\","
    "\"afmt\":\"{{FrontSide}}<hr id=answer><div class=reading>{{Reading}}</div><div>{{Meaning}}</div>\","
    "\"did\":null,\"bqfmt\":\"\",\"bafmt\":\"\"}],\"flds\":[%s,%s,%s],"
    "\"css\":\".card{font-family:sans-serif;font-size:24px;text-align:center}.word{font-size:48px}"
    ".reading{font-size:28px}\",\"latexPre\":\"\",\"latexPost\":\"\",\"tags\":[],\"vers\":[],"
    "\"req\":[[0,\"any\",[0]]]}}";
static const char DECK[] = "\"%lld\":{\"id\":%lld,\"name\":\"%s\",\"mod\":%lld,\"usn\":-1,\"lrnToday\":[0,0],"
                           "\"revToday\":[0,0],\"newToday\":[0,0],\"timeToday\":[0,0],\"collapsed\":false,"
                           "\"browserCollapsed\":false,\"desc\":\"%s\",\"dyn\":0,\"conf\":1,\"extendNew\":0,"
                           "\"extendRev\":0}";
static const char DCONF[] =
    "{\"1\":{\"id\":1,\"name\":\"Default\",\"mod\":0,\"usn\":0,\"maxTaken\":60,\"autoplay\":true,\"timer\":0,"
    "\"replayq\":true,\"dyn\":false,\"new\":{\"delays\":[1,10],\"ints\":[1,4,0],\"initialFactor\":2500,"
    "\"order\":1,\"perDay\":20,\"bury\":false},\"rev\":{\"perDay\":200,\"ease4\":1.3,\"ivlFct\":1,"
    "\"maxIvl\":36500,\"bury\":false,\"hardFactor\":1.2},\"lapse\":{\"delays\":[10],\"mult\":0,\"minInt\":1,"
    "\"leechFails\":8,\"leechAction\":1}}}";
static const char CONF[] =
    "{\"nextPos\":%d,\"estTimes\":true,\"activeDecks\":[1],\"sortType\":\"noteFld\",\"timeLim\":0,"
    "\"sortBackwards\":false,\"addToCur\":true,\"curDeck\":1,\"newSpread\":0,\"dueCounts\":true,"
    "\"curModel\":%lld,\"collapseTime\":1200}";

// Plain text as an Anki field (HTML): & < > escaped.
static void appendEscaped(sqlite3_str *out, const char *text)
{
    for (const char *c = text ? text : ""; *c; c++) {
        switch (*c) {
            case '&': sqlite3_str_appendall(out, "&amp;"); break;
            case '<': sqlite3_str_appendall(out, "&lt;"); break;
            case '>': sqlite3_str_appendall(out, "&gt;"); break;
            default: sqlite3_str_appendchar(out, 1, *c);
        }
    }
}

int64_t apkgChecksum(const char *field)
{
    static const struct {
        const char *entity, *letter;
    } ENTITIES[] = {{"&amp;", "&"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}};
    sqlite3_str *plain = sqlite3_str_new(NULL);
    for (const char *c = field; *c;) {
        size_t i = 0;
        while (i < sizeof(ENTITIES) / sizeof(ENTITIES[0]) && strncmp(c, ENTITIES[i].entity, strlen(ENTITIES[i].entity)))
            i++;
        const char *close = *c == '<' ? strchr(c, '>') : NULL;
        if (close)
            c = close + 1;
        else if (i < sizeof(ENTITIES) / sizeof(ENTITIES[0])) {
            sqlite3_str_appendall(plain, ENTITIES[i].letter);
            c += strlen(ENTITIES[i].entity);
        } else
            sqlite3_str_appendchar(plain, 1, *c++);
    }
    uint8_t digest[20];
    kdSha1(sqlite3_str_value(plain) ? sqlite3_str_value(plain) : "", (size_t)sqlite3_str_length(plain), digest);
    sqlite3_free(sqlite3_str_finish(plain));
    return (int64_t)((uint32_t)digest[0] << 24 | (uint32_t)digest[1] << 16 | (uint32_t)digest[2] << 8 | digest[3]);
}

static char *modelsJson(int64_t secs)
{
    char word[160], reading[160], meaning[160];
    snprintf(word, sizeof(word), FIELD, "Word", 0);
    snprintf(reading, sizeof(reading), FIELD, "Reading", 1);
    snprintf(meaning, sizeof(meaning), FIELD, "Meaning", 2);
    return sqlite3_mprintf(MODEL, MODEL_ID, MODEL_ID, (long long)secs, DECK_ID, word, reading, meaning);
}

static char *decksJson(int64_t secs)
{
    char *first = sqlite3_mprintf(DECK, 1ll, 1ll, "Default", (long long)secs, "");
    char *ours = sqlite3_mprintf(DECK, DECK_ID, DECK_ID, APKG_DECK, (long long)secs, "Words saved in KaiJisho.");
    char *both = first && ours ? sqlite3_mprintf("{%s,%s}", first, ours) : NULL;
    sqlite3_free(first);
    sqlite3_free(ours);
    return both;
}

static bool addCol(sqlite3 *db, int count, int64_t now_ms)
{
    int64_t secs = now_ms / 1000;
    char *models = modelsJson(secs), *decks = decksJson(secs), *conf = sqlite3_mprintf(CONF, count + 1, MODEL_ID);
    sqlite3_stmt *stmt = NULL;
    bool good = models && decks && conf &&
                sqlite3_prepare_v2(db, "INSERT INTO col VALUES (1, ?, ?, ?, 11, 0, 0, 0, ?, ?, ?, ?, '{}')", -1, &stmt,
                                   NULL) == SQLITE_OK;
    if (good) {
        sqlite3_bind_int64(stmt, 1, secs / 86400 * 86400);
        sqlite3_bind_int64(stmt, 2, now_ms);
        sqlite3_bind_int64(stmt, 3, now_ms);
        sqlite3_bind_text(stmt, 4, conf, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 5, models, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 6, decks, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 7, DCONF, -1, SQLITE_STATIC);
        good = sqlite3_step(stmt) == SQLITE_DONE;
    }
    sqlite3_finalize(stmt);
    sqlite3_free(models);
    sqlite3_free(decks);
    sqlite3_free(conf);
    return good;
}

static bool addNote(sqlite3_stmt *note, sqlite3_stmt *card, const ApkgNote *n, int index, int64_t now_ms)
{
    sqlite3_str *fields = sqlite3_str_new(NULL);
    appendEscaped(fields, n->word);
    sqlite3_str_appendall(fields, FIELD_SEPARATOR);
    appendEscaped(fields, n->reading);
    sqlite3_str_appendall(fields, FIELD_SEPARATOR);
    appendEscaped(fields, n->meaning);
    char *flds = sqlite3_str_finish(fields), guid[32], *first = flds ? strdup(flds) : NULL;
    if (first)
        first[strcspn(first, FIELD_SEPARATOR)] = 0;
    snprintf(guid, sizeof(guid), "kaijisho-%d", n->entry);
    int64_t id = now_ms + index;
    sqlite3_bind_int64(note, 1, id);
    sqlite3_bind_text(note, 2, guid, -1, SQLITE_STATIC);
    sqlite3_bind_text(note, 3, flds ? flds : "", -1, SQLITE_STATIC);
    sqlite3_bind_text(note, 4, n->word ? n->word : "", -1, SQLITE_STATIC);
    sqlite3_bind_int64(note, 5, apkgChecksum(first ? first : ""));
    sqlite3_bind_int64(card, 1, id);
    sqlite3_bind_int64(card, 2, id);
    sqlite3_bind_int(card, 3, index + 1);
    bool good = flds && first && sqlite3_step(note) == SQLITE_DONE && sqlite3_step(card) == SQLITE_DONE;
    sqlite3_reset(note);
    sqlite3_reset(card);
    sqlite3_free(flds);
    free(first);
    return good;
}

static bool addNotes(sqlite3 *db, const ApkgNote *notes, int count, int64_t now_ms)
{
    char *note_sql = sqlite3_mprintf("INSERT INTO notes VALUES (?1, ?2, %lld, %lld, -1, ' " APKG_TAG " ', ?3, ?4, ?5, 0, '')",
                                     MODEL_ID, (long long)(now_ms / 1000));
    char *card_sql = sqlite3_mprintf("INSERT INTO cards VALUES (?1, ?2, %lld, 0, %lld, -1, 0, 0, ?3, 0, 0, 0, 0, 0, 0, 0, 0, '')",
                                     DECK_ID, (long long)(now_ms / 1000));
    sqlite3_stmt *note = NULL, *card = NULL;
    bool good = note_sql && card_sql && sqlite3_prepare_v2(db, note_sql, -1, &note, NULL) == SQLITE_OK &&
                sqlite3_prepare_v2(db, card_sql, -1, &card, NULL) == SQLITE_OK;
    for (int i = 0; good && i < count; i++)
        good = addNote(note, card, &notes[i], i, now_ms);
    sqlite3_finalize(note);
    sqlite3_finalize(card);
    sqlite3_free(note_sql);
    sqlite3_free(card_sql);
    return good;
}

// The collection's bytes, from sqlite3_malloc (sqlite3_free them); NULL if it couldn't be made.
static unsigned char *collection(const ApkgNote *notes, int count, int64_t now_ms, sqlite3_int64 *size)
{
    sqlite3 *db = NULL;
    unsigned char *bytes = NULL;
    if (sqlite3_open(":memory:", &db) == SQLITE_OK && sqlite3_exec(db, SCHEMA, NULL, NULL, NULL) == SQLITE_OK &&
        sqlite3_exec(db, "BEGIN", NULL, NULL, NULL) == SQLITE_OK && addCol(db, count, now_ms) &&
        addNotes(db, notes, count, now_ms) && sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) == SQLITE_OK)
        bytes = sqlite3_serialize(db, "main", size, 0);
    sqlite3_close(db);
    return bytes;
}

bool apkgWrite(const char *path, const ApkgNote *notes, int count, int64_t now_ms)
{
    char fresh[1024];
    if (access(path, F_OK) == 0 || snprintf(fresh, sizeof(fresh), "%s" NEW_SUFFIX, path) >= (int)sizeof(fresh))
        return false;
    sqlite3_int64 size = 0;
    unsigned char *bytes = collection(notes, count, now_ms, &size);
    const ZipEntry entries[] = {{"collection.anki2", bytes, (size_t)size}, {"media", "{}", 2}};
    bool good = bytes && zipWrite(fresh, entries, 2);
    sqlite3_free(bytes);
    good = good && access(path, F_OK) != 0 && rename(fresh, path) == 0;
    if (!good)
        remove(fresh);
    return good;
}

bool apkgFreeName(const char *folder, const char *base, char *out, size_t size)
{
    for (int n = 1; n <= NAMES_MAX; n++) {
        int length = n == 1 ? snprintf(out, size, "%s/%s" APKG_EXTENSION, folder, base)
                            : snprintf(out, size, "%s/%s-%d" APKG_EXTENSION, folder, base, n);
        if (length < 0 || (size_t)length >= size)
            return false;
        if (access(out, F_OK) != 0)
            return true;
    }
    return false;
}
