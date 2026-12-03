// Damaged databases: bytes changed in copies of the fixtures, and random records; damaged answers about a release and
// damaged .zst downloads. Nothing may crash, hang or read out of its memory. fuzz_db SECONDS [SEED]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <zstd.h>

#include "check.h"
#include "datarelease.h"
#include "datawrite.h"
#include "kd_files.h"
#include "kd_sha256.h"
#include "kd_hand.h"
#include "kd_kana.h"
#include "kd_kanji.h"
#include "kd_names.h"
#include "kd_search.h"

#define COPY "fixtures/fuzzed.db"
#define FILE_MAX (4 << 20)

static const char *const FILES[KD_PACKAGES] = {FIXTURES "/kd2-core-20261201.db", FIXTURES "/kd2-examples-20261201.db",
                                               FIXTURES "/kd2-spanish-20261201.db", FIXTURES "/kd2-names-20261201.db"};
static uint8_t g_bytes[FILE_MAX], g_changed[FILE_MAX];
static uint64_t g_random;
static int g_opened, g_rounds, g_releases, g_written;
static uint8_t g_packed[FILE_MAX], g_damaged[FILE_MAX];
static size_t g_packed_size;
static char g_release[16384];

static uint32_t rnd(uint32_t limit)
{
    g_random = g_random * 6364136223846793005u + 1442695040888963407u;
    return (uint32_t)(g_random >> 33) % limit;
}

static bool stopLate(void *data)
{
    return --*(int *)data < 0;
}

static void useCore(KdDb *db, KdSearch *s)
{
    static KdHits hits;
    static const char *const TEXTS[] = {"食べさせられた", "はし", "は", "勉強した", "コーヒー", "バス"};
    for (size_t i = 0; i < sizeof(TEXTS) / sizeof(TEXTS[0]); i++) {
        kdSearchJapanese(s, db, TEXTS[i], &hits);
        kdLookupAt(s, db, TEXTS[i], &hits);
    }
    kdSearchRomaji(s, db, "tabemono", &hits);
    KdEntry e;
    for (int id = 1000; id <= 1120; id += 10)
        if (kdEntryLoad(db, id, &e)) {
            char summary[40];
            kdEntrySummary(&e, summary, sizeof(summary));
            kdEntryHead(db, &e);
            kdEntryReading(db, &e);
            kdEntryFree(&e);
        }
    KdKanji k;
    if (kdKanjiLoad(db, 0x98DF, &k))
        kdKanjiFree(&k);
    KdDrawing d;
    if (kdDrawingLoad(db, 0x98DF, &d))
        kdDrawingFree(&d);
    static KdComponents c;
    static uint32_t found[KD_KANJI_HITS_MAX];
    bool chosen[KD_COMPONENTS_MAX] = {true, false, true}, possible[KD_COMPONENTS_MAX];
    if (kdComponentsLoad(db, &c)) {
        kdKanjiByComponents(&c, chosen, found, possible);
        kdComponentsFree(&c);
    }
    kdKanjiByReading(db, "しょく", found);
    KdHand *hand = kdHandNew(db, NULL, 0);
    if (hand) {
        static KdInk ink;
        KdHandHit hits_of[KD_HAND_HITS];
        ink.count = 0;
        kdInkBegin(&ink, 1, 2);
        kdInkAdd(&ink, 50, 60, 1);
        kdHandRecognize(hand, &ink, hits_of);
        kdHandFree(hand);
    }
}

static void use(KdDb *db, KdPackage package, KdSearch *s)
{
    static KdHits hits;
    int steps = 200;  // A damaged tree can go round: the progress handler stops it.
    kdDbSetStop(db, stopLate, &steps);
    if (package == KD_PACKAGE_CORE)
        useCore(db, s);
    KdExamples x;
    if (package == KD_PACKAGE_EXAMPLES && kdExamplesLoad(db, 1000, "de", &x))
        kdExamplesFree(&x);
    KdEntry e;
    if (package == KD_PACKAGE_SPANISH && kdEntryLoadSpanish(db, 1000, &e))
        kdEntryFree(&e);
    if (package == KD_PACKAGE_SPANISH && kdKanjiLoadSpanish(db, 0x98DF, &e))
        kdEntryFree(&e);
    KdName names[KD_NAMES_MAX];
    if (package == KD_PACKAGE_NAMES) {
        kdNamesSearch(db, "tanaka", names, KD_NAMES_MAX);
        kdNamesSearch(db, "東京", names, 3);
    }
    if (package == KD_PACKAGE_CORE || package == KD_PACKAGE_SPANISH) {
        kdSearchGloss(db, "eat food", &hits);
        kdSearchGloss(db, "comer", &hits);
        kdSearchGloss(db, "e", &hits);
    }
}

static size_t readFile(const char *path)
{
    FILE *f = fopen(path, "rb");
    size_t size = f ? fread(g_bytes, 1, FILE_MAX, f) : 0;
    if (f)
        fclose(f);
    return size;
}

static void fuzzFile(KdPackage package, KdSearch *s)
{
    size_t size = readFile(FILES[package]);
    if (size == 0)
        exit(2);
    memcpy(g_changed, g_bytes, size);
    int changes = 1 + (int)rnd(rnd(4) ? 8 : 400);
    for (int i = 0; i < changes; i++)  // The first page is the one every open needs: changed less.
        g_changed[rnd(8) ? 100 + rnd((uint32_t)size - 100) : rnd((uint32_t)size)] = (uint8_t)rnd(256);
    if (rnd(10) == 0)
        size = rnd((uint32_t)size);
    FILE *f = fopen(COPY, "wb");
    if (!f || fwrite(g_changed, 1, size, f) != size)
        exit(2);
    fclose(f);
    KdDbStatus status;
    KdDb *db = kdDbOpen(COPY, package, &status);
    g_opened += db != NULL;
    if (db)
        use(db, package, s);
    kdDbClose(db);
}

static KdDb *g_names;  // The fixture's, undamaged: random texts are searched in it.

static void fuzzText(void)
{
    static KdForms forms;
    static char kana[KD_ROMAJI_MAX][KD_WORD_MAX];
    char text[300], key[KD_WORD_MAX];
    size_t size = rnd(sizeof(text) - 1);
    bool japanese = rnd(2);
    for (size_t i = 0; i < size; i++)
        text[i] = japanese ? (char)("\xE3\x81\x82\xE3\x82\x8B"[i % 6] ^ (rnd(9) ? 0 : (char)rnd(64)))
                           : (char)(rnd(5) ? "naiueokst"[rnd(9)] : (char)rnd(256));
    text[size] = 0;
    kdRomajiToKana(text, kana);
    static KdName names[KD_NAMES_MAX];
    if (g_names)
        kdNamesSearch(g_names, text, names, 1 + (int)rnd(KD_NAMES_MAX));
    if (kdNormalize(text, strlen(text), key) > 0)
        kdDeinflect(key, &forms);
}

#define PART "fixtures/fuzzed.db.part"

// GitHub's answer, damaged: read or refused, never more.
static void fuzzRelease(void)
{
    static char json[sizeof(g_release)];
    size_t size = strlen(g_release);
    memcpy(json, g_release, size + 1);
    for (int i = 0, n = 1 + (int)rnd(6); i < n; i++)
        json[rnd((uint32_t)size)] = rnd(3) ? "{}[]\",:0123456789 ab"[rnd(20)] : (char)(1 + rnd(255));
    if (rnd(6) == 0)
        json[rnd((uint32_t)size)] = 0;
    DataRelease r;
    if (dataReadRelease(json, "kaijisho", &r))
        g_releases++;
    for (int i = 0; i < DATA_PACKAGES; i++)
        if (r.assets[i].name[0] && (r.assets[i].size <= 0 || r.assets[i].size > DATA_PACKED_MAX))
            exit(3);
}

// A download of the core database, damaged (its digest is that of the damaged bytes), in pieces of any size.
static void fuzzDownload(void)
{
    size_t size = g_packed_size;
    memcpy(g_damaged, g_packed, size);
    for (int i = 0, n = (int)rnd(4); i < n; i++)
        g_damaged[rnd((uint32_t)size)] = (uint8_t)rnd(256);
    if (rnd(5) == 0)
        size = rnd((uint32_t)size);
    char sha[KD_SHA256_HEX];
    KdSha256 h;
    kdSha256Init(&h);
    kdSha256Update(&h, g_damaged, size);
    kdSha256Hex(&h, sha);
    DataWriter *w = dataWriterOpen(PART, sha, size ? (int64_t)size : 1, rnd(4) ? -1 : (int64_t)rnd(1 << 20));
    if (!w)
        exit(2);
    for (size_t at = 0; at < size;) {
        size_t piece = 1 + rnd(rnd(2) ? 64 : 70000);
        piece = piece > size - at ? size - at : piece;
        if (!dataWriterPut(w, g_damaged + at, piece))
            break;
        at += piece;
    }
    DataWriteResult result = rnd(20) ? dataWriterFinish(w) : (dataWriterAbort(w), DATA_WRITE_DAMAGED);
    FILE *f = fopen(PART, "rb");
    if (f)
        fclose(f);
    if ((result == DATA_WRITE_OK) != (f != NULL) || (result == DATA_WRITE_OK && !kdFileUsable(PART)))
        exit(4);  // Only a good download is kept, and it opens.
    g_written += result == DATA_WRITE_OK;
    remove(PART);
}

static void readDownloads(void)
{
    size_t size = readFile(FILES[KD_PACKAGE_CORE]);
    g_packed_size = ZSTD_compress(g_packed, sizeof(g_packed), g_bytes, size, 3);
    FILE *f = fopen("../data-test-release.json", "rb");
    size_t n = f ? fread(g_release, 1, sizeof(g_release) - 1, f) : 0;
    if (f)
        fclose(f);
    if (ZSTD_isError(g_packed_size) || n == 0)
        exit(2);
    g_release[n] = 0;
    updateSetSite("http://PC-IP:8099");
}

int main(int argc, char **argv)
{
    int seconds = argc > 1 ? atoi(argv[1]) : 60;
    g_random = argc > 2 ? strtoull(argv[2], NULL, 10) : (uint64_t)time(NULL);
    printf("seed %llu\n", (unsigned long long)g_random);
    KdSearch *s = kdSearchNew();
    readDownloads();
    KdDbStatus status;
    g_names = kdDbOpen(FILES[KD_PACKAGE_NAMES], KD_PACKAGE_NAMES, &status);
    if (!g_names)
        return 2;
    for (time_t end = time(NULL) + seconds; time(NULL) < end; g_rounds++) {
        fuzzFile((KdPackage)(rnd(4) ? KD_PACKAGE_CORE : rnd(KD_PACKAGES)), s);
        for (int i = 0; i < 20; i++)
            fuzzText();
        for (int i = 0; i < 20; i++)
            fuzzRelease();
        fuzzDownload();
    }
    kdSearchFree(s);
    kdDbClose(g_names);
    remove(COPY);
    printf("%d damaged databases, %d opened, %d texts\n", g_rounds, g_opened, g_rounds * 20);
    printf("%d damaged releases, %d read; %d damaged downloads, %d kept\n", g_rounds * 20, g_releases, g_rounds,
           g_written);
    return 0;
}
