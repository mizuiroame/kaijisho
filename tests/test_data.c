// The databases of make_fixture.py: opening, words, kanji, searches and the worker thread.
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "check.h"
#include "kd_kanji.h"
#include "kd_reader.h"
#include "kd_text.h"
#include "kd_worker.h"

#define CORE FIXTURES "/kd2-core-20261201.db"
#define EXAMPLES FIXTURES "/kd2-examples-20261201.db"
#define SPANISH FIXTURES "/kd2-spanish-20261201.db"
#define TEMPORARY FIXTURES "/changed.db"

static KdDb *openDb(const char *path, KdPackage package)
{
    KdDbStatus status;
    KdDb *db = kdDbOpen(path, package, &status);
    CHECK(db && status == KD_DB_OK);
    return db;
}

void testReader(void)
{
    static const uint8_t BYTES[] = {5, 0x81, 1, 2, 'h', 'i', 3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 1};
    KdArena *arena = kdArenaNew();
    KdReader r = {.at = BYTES, .end = BYTES + sizeof(BYTES), .arena = arena};
    CHECK(kdReadNumber(&r) == 5 && kdReadNumber(&r) == 129);
    CHECK(strcmp(kdReadText(&r), "hi") == 0 && kdReadSigned(&r) == -2 && !r.bad);
    CHECK(kdReadNumber(&r) == 0 && r.bad);  // A number of more than 32 bits.
    CHECK(kdReadNumber(&r) == 0 && strcmp(kdReadText(&r), "") == 0 && kdReadArray(&r, 3, 8) == NULL);
    r = (KdReader){.at = BYTES, .end = BYTES + 1, .arena = arena};
    CHECK(kdReadCount(&r) == 0 && r.bad && !kdReadFinished(&r));  // 5 items in no bytes.
    r = (KdReader){.at = BYTES, .end = BYTES, .arena = arena};
    CHECK(kdReadFinished(&r) && kdReadNumber(&r) == 0 && r.bad);
    CHECK(kdArenaAlloc(arena, 100000) && kdArenaAlloc(arena, 1));
    kdArenaFree(arena);
    kdArenaFree(NULL);
}

// A copy of the core database with some bytes changed.
static void changeFile(long offset, const void *bytes, size_t size, long keep)
{
    FILE *in = fopen(CORE, "rb"), *out = fopen(TEMPORARY, "wb");
    CHECK(in && out);
    for (int c, i = 0; in && out && (c = fgetc(in)) != EOF && (keep < 0 || i < keep); i++)
        fputc(i >= offset && i < offset + (long)size ? ((const char *)bytes)[i - offset] : c, out);
    if (in)
        fclose(in);
    if (out)
        fclose(out);
}

static KdDbStatus openStatus(const char *path, KdPackage package)
{
    KdDbStatus status;
    KdDb *db = kdDbOpen(path, package, &status);
    CHECK((db != NULL) == (status == KD_DB_OK));
    kdDbClose(db);
    return status;
}

void testDb(void)
{
    KdDb *db = openDb(CORE, KD_PACKAGE_CORE);
    CHECK(strcmp(kdDbDate(db), "2026-12-01") == 0 && kdDbPackage(db) == KD_PACKAGE_CORE);
    CHECK(kdDbTag(db, 1) && strcmp(kdDbTag(db, 1)->code, "ksb") == 0);
    CHECK(!kdDbTag(db, 0) && !kdDbTag(db, 1000));
    kdDbClose(db);
    kdDbClose(NULL);
    CHECK(openStatus("no-such.db", KD_PACKAGE_CORE) == KD_DB_MISSING);
    CHECK(openStatus(CORE, KD_PACKAGE_EXAMPLES) == KD_DB_OTHER);
    CHECK(openStatus("../make_fixture.py", KD_PACKAGE_CORE) == KD_DB_DAMAGED);
    changeFile(60, "\0\0\0\1", 4, -1);  // user_version 1.
    CHECK(openStatus(TEMPORARY, KD_PACKAGE_CORE) == KD_DB_OLDER);
    changeFile(60, "\0\0\0\3", 4, -1);
    CHECK(openStatus(TEMPORARY, KD_PACKAGE_CORE) == KD_DB_NEWER);
    changeFile(60, "\0\0\0\0", 4, -1);
    CHECK(openStatus(TEMPORARY, KD_PACKAGE_CORE) == KD_DB_DAMAGED);
    changeFile(68, "ABCD", 4, -1);  // application_id.
    CHECK(openStatus(TEMPORARY, KD_PACKAGE_CORE) == KD_DB_OTHER);
    changeFile(0, "", 0, 0);
    CHECK(openStatus(TEMPORARY, KD_PACKAGE_CORE) != KD_DB_OK);
    changeFile(0, "", 0, 50);
    CHECK(openStatus(TEMPORARY, KD_PACKAGE_CORE) != KD_DB_OK);
    changeFile(0, "", 0, 4096);
    CHECK(openStatus(TEMPORARY, KD_PACKAGE_CORE) != KD_DB_OK);
    remove(TEMPORARY);
}

static void testExamplesAndSpanish(void)
{
    KdDb *examples = openDb(EXAMPLES, KD_PACKAGE_EXAMPLES), *spanish = openDb(SPANISH, KD_PACKAGE_SPANISH);
    KdExamples x;
    CHECK(kdExamplesLoad(examples, 1000, "en", &x) && x.count == 1);  // One has no author, another is gone.
    CHECK(strcmp(x.items[0].word, "食べた") == 0 && x.items[0].sense == 0);
    CHECK(x.items[0].japanese.id == 1 && strcmp(x.items[0].japanese.author, "ann") == 0);
    CHECK(x.items[0].english.id == 12 && strcmp(x.items[0].english.author, "cid") == 0);
    CHECK(x.items[0].spanish.id == 21 && strcmp(x.items[0].spanish.text, "Comí una manzana.") == 0);
    CHECK(x.items[0].local.id == 0 && x.items[0].local.text[0] == 0);  // English: no other one.
    kdExamplesFree(&x);
    CHECK(kdExamplesLoad(examples, 1000, "es", &x) && x.items[0].local.id == 21);
    kdExamplesFree(&x);
    CHECK(kdExamplesLoad(examples, 1000, "de", &x) && x.items[0].local.id == 31);  // The oldest with an author.
    CHECK(strcmp(x.items[0].local.text, "Ich aß einen Apfel.") == 0 && strcmp(x.items[0].local.author, "ema") == 0);
    kdExamplesFree(&x);
    CHECK(kdExamplesLoad(examples, 1000, "fr", &x) && x.items[0].local.id == 0);  // Its only one has no author.
    kdExamplesFree(&x);
    CHECK(kdExamplesLoad(examples, 1000, "it.txt", &x) && x.items[0].local.id == 0 && x.count == 1);
    kdExamplesFree(&x);
    CHECK(kdExamplesLoad(examples, 1010, "de", &x) && x.count == 0);
    kdExamplesFree(&x);
    KdEntry entry;
    CHECK(kdEntryLoadSpanish(spanish, 1000, &entry) && entry.sense_count == 1 && entry.senses[0].gloss_count == 2);
    CHECK(strcmp(entry.senses[0].glosses[1].text, "ingerir (un alimento)") == 0);
    kdEntryFree(&entry);
    CHECK(!kdEntryLoadSpanish(spanish, 1010, &entry));
    CHECK(kdKanjiLoadSpanish(spanish, 0x98DF, &entry) && strcmp(entry.senses[0].glosses[0].text, "comida") == 0);
    kdEntryFree(&entry);
    CHECK(!kdKanjiLoadSpanish(spanish, 0x6A4B, &entry));
    KdHits hits;
    kdSearchGloss(spanish, "COMER", &hits);
    CHECK(hits.count == 1 && hits.items[0].entry == 1000 && !hits.stopped);
    kdDbClose(examples);
    kdDbClose(spanish);
}

void testEntry(void)
{
    KdDb *core = openDb(CORE, KD_PACKAGE_CORE);
    KdEntry e;
    char summary[64];
    CHECK(kdEntryLoad(core, 1000, &e) && e.kanji_count == 2 && e.kana_count == 1 && e.sense_count == 2);
    CHECK(e.jlpt == 5);  // Of N3 and N5, the easiest.
    CHECK(strcmp(e.kanji[0].text, "食べる") == 0 && e.kanji[0].common && !e.kanji[1].common);
    CHECK(strcmp(kdDbTag(core, e.kanji[1].info.items[0])->code, "sK") == 0);
    CHECK(e.senses[0].pos.count == 2 && e.senses[1].pos.count == 2);  // The second has the first's.
    CHECK(strcmp(kdEntryHead(core, &e), "食べる") == 0 && strcmp(kdEntryReading(core, &e), "たべる") == 0);
    kdEntrySummary(&e, summary, sizeof(summary));
    CHECK(strcmp(summary, "to eat; to live on (e.g. a salary), to live off") == 0);
    kdEntrySummary(&e, summary, 8);
    CHECK(strcmp(summary, "to eat;") == 0);
    kdEntryFree(&e);
    CHECK(kdEntryLoad(core, 1040, &e) && kdEntryUsuallyKana(core, &e) && e.senses[0].loan_count == 1);
    CHECK(strcmp(e.senses[0].loans[0].language, "dut") == 0 && strcmp(e.senses[0].loans[0].text, "koffie") == 0);
    kdEntryFree(&e);
    CHECK(kdEntryLoad(core, 1070, &e) && strcmp(e.senses[0].glosses[1].text, "edge & \"tip\"") == 0);
    kdEntryFree(&e);
    CHECK(kdEntryLoad(core, 1090, &e) && kdEntryHead(core, &e) == NULL);
    kdEntryFree(&e);
    CHECK(kdEntryLoad(core, 1120, &e) && e.senses[0].only_kana.count == 1 && e.senses[0].see.count == 1);
    CHECK(strcmp(e.senses[0].notes.items[0], "a note") == 0 && strcmp(e.senses[0].opposite.items[0], "ここ") == 0);
    CHECK(e.senses[0].dialect.count == 1 && e.senses[0].only_kanji.count == 0);
    kdEntryFree(&e);
    CHECK(!kdEntryLoad(core, 5, &e) && e.arena == NULL);
    kdDbClose(core);
    testExamplesAndSpanish();
}

static bool near(float a, float b)
{
    return a - b < 0.006f && b - a < 0.006f;
}

void testKanji(void)
{
    KdDb *core = openDb(CORE, KD_PACKAGE_CORE);
    KdKanji k;
    CHECK(kdKanjiLoad(core, 0x98DF, &k) && k.grade == 2 && k.strokes == 9 && k.frequency == 328 && k.old_jlpt == 4);
    CHECK(k.radical == 184 && k.jlpt == 4 && k.on.count == 1 && strcmp(k.kun.items[0], "た.べる") == 0);
    CHECK(strcmp(k.names.items[0], "ぐい") == 0 && k.meanings.count == 2 && strcmp(k.parts, "食夭") == 0);
    kdKanjiFree(&k);
    CHECK(kdKanjiLoad(core, 0x6A4B, &k) && k.on.count == 0 && k.strokes == 16 && strcmp(k.parts, "木夭") == 0);
    kdKanjiFree(&k);
    CHECK(!kdKanjiLoad(core, 'x', &k));
    KdDrawing d;
    CHECK(kdDrawingLoad(core, 0x98DF, &d) && d.count == 2 && d.strokes[0].curve_count == 2);
    const KdPoint *p = d.strokes[0].points;
    CHECK(near(p[0].x, 10) && near(p[1].x, 11.5f) && near(p[1].y, 22) && near(p[2].y, 16) && near(p[3].x, 15.25f));
    CHECK(near(p[4].x, 17.5f) && near(p[4].y, 36) && near(p[6].x, 50.12f) && near(p[6].y, 60));  // S's mirrored point.
    CHECK(near(d.strokes[1].points[3].y, 8));
    kdDrawingFree(&d);
    CHECK(!kdDrawingLoad(core, 0x6A4B, &d));
    uint32_t found[KD_KANJI_HITS_MAX];
    CHECK(kdKanjiByReading(core, "しょく", found) == 1 && found[0] == 0x98DF);
    CHECK(kdKanjiByReading(core, "たべる", found) == 1 && kdKanjiByReading(core, "た", found) == 1);
    CHECK(kdKanjiByReading(core, "ぐい", found) == 1 && kdKanjiByReading(core, "", found) == 0);
    int words[4];
    CHECK(kdKanjiWords(core, 0x98DF, words, 4) == 2 && kdKanjiWords(core, 0x98DF, words, 1) == 1);
    KdComponents c;
    bool chosen[KD_COMPONENTS_MAX] = {false}, possible[KD_COMPONENTS_MAX];
    CHECK(kdComponentsLoad(core, &c) && c.count == 4 && strcmp(c.items[1].shape, "⺅") == 0);
    CHECK(kdKanjiByComponents(&c, chosen, found, possible) == 0 && possible[0] && possible[1] && possible[2]);
    chosen[2] = true;
    CHECK(kdKanjiByComponents(&c, chosen, found, possible) == 2 && possible[0] && !possible[1] && possible[2]);
    chosen[0] = true;
    CHECK(kdKanjiByComponents(&c, chosen, found, possible) == 1 && found[0] == 0x6A4B);
    chosen[1] = true;
    CHECK(kdKanjiByComponents(&c, chosen, found, possible) == 0);
    kdComponentsFree(&c);
    kdDbClose(core);
}

// The entries of the hits, as "1000 1010".
static const char *listHits(const KdHits *hits)
{
    static char out[1024];
    size_t used = 0;
    out[0] = 0;
    for (int i = 0; i < hits->count && used + 16 < sizeof(out); i++)
        used += (size_t)snprintf(out + used, sizeof(out) - used, "%s%d", i ? " " : "", hits->items[i].entry);
    return out;
}

static bool isList(const KdHits *hits, const char *expected)
{
    bool good = strcmp(listHits(hits), expected) == 0 && !hits->stopped;
    if (!good)
        fprintf(stderr, "got: %s, expected: %s\n", listHits(hits), expected);
    return good;
}

static bool stopAlways(void *data)
{
    (void)data;
    return true;
}

static void testGloss(KdDb *core)
{
    KdHits h;
    kdSearchGloss(core, "eat", &h);
    CHECK(isList(&h, "1000"));
    kdSearchGloss(core, "to eat", &h);
    CHECK(isList(&h, "1000"));
    kdSearchGloss(core, "salary live", &h);
    CHECK(isList(&h, "1000"));
    kdSearchGloss(core, "exp", &h);  // Only the start of a word.
    CHECK(isList(&h, "1080"));
    kdSearchGloss(core, "\" OR gloss_en:* NEAR(", &h);
    CHECK(h.count == 0 && !h.stopped);
    kdSearchGloss(core, "", &h);
    CHECK(h.count == 0 && !h.stopped);
    kdSearchGloss(core, "a b c d e f g h i j k l m n", &h);
    CHECK(h.count == 0 && !h.stopped);
    kdSearchGloss(core, "\xFF\xC3", &h);
    CHECK(h.count == 0);
}

void testSearch(void)
{
    KdDb *core = openDb(CORE, KD_PACKAGE_CORE);
    KdSearch *s = kdSearchNew();
    KdHits h;
    kdSearchJapanese(s, core, "食べる", &h);
    CHECK(isList(&h, "1000") && h.items[0].match == KD_MATCH_EXACT);
    kdSearchJapanese(s, core, "食べさせられた", &h);
    CHECK(isList(&h, "1000") && h.items[0].match == KD_MATCH_INFLECTED && h.items[0].trace_count == 3);
    CHECK(strcmp(kdTransformName(h.items[0].trace[0]), "causative") == 0);
    kdSearchJapanese(s, core, "はし", &h);
    CHECK(isList(&h, "1050 1060 1070 1100") && h.items[3].match == KD_MATCH_PREFIX);
    kdSearchJapanese(s, core, "勉強した", &h);
    CHECK(isList(&h, "1020") && h.items[0].trace_count == 1);
    kdSearchJapanese(s, core, "高く", &h);
    CHECK(isList(&h, "1080"));
    kdSearchJapanese(s, core, "バス", &h);
    CHECK(isList(&h, "1090 1110"));
    kdSearchJapanese(s, core, "あしこ", &h);  // For search only, but found when it's whole.
    CHECK(isList(&h, "1120"));
    kdSearchJapanese(s, core, "あし", &h);
    CHECK(isList(&h, ""));
    kdSearchJapanese(s, core, "", &h);
    CHECK(isList(&h, ""));
    kdSearchRomaji(s, core, "kōhī", &h);
    CHECK(isList(&h, "1040"));
    kdSearchRomaji(s, core, "tabeta", &h);
    CHECK(isList(&h, "1000"));
    kdSearchRomaji(s, core, "bridge", &h);
    CHECK(isList(&h, ""));
    kdLookupAt(s, core, "食べ物を食べた。", &h);
    CHECK(h.count >= 1 && h.items[0].entry == 1010 && h.items[0].matched == 9 && h.items[1].entry == 1000);
    kdLookupAt(s, core, "走っているよ", &h);
    CHECK(isList(&h, "1100") && h.items[0].matched == 15);
    kdLookupAt(s, core, "ばすとコーヒー", &h);  // The katakana after it doesn't count.
    CHECK(isList(&h, "1090 1110") && h.items[0].rank == 60);
    kdLookupAt(s, core, "。", &h);
    CHECK(isList(&h, ""));
    testGloss(core);
    kdDbSetStop(core, stopAlways, NULL);
    kdSearchJapanese(s, core, "はし", &h);  // Too short to be stopped, or stopped: never wrong.
    CHECK(h.stopped || h.count == 4);
    kdSearchFree(s);
    kdDbClose(core);
}

static void pause1ms(void)
{
    struct timespec ts = {0, 1000000};
    nanosleep(&ts, NULL);
}

static KdResults *waitResults(KdWorker *w)
{
    KdResults *r = NULL;
    for (int i = 0; i < 5000 && !(r = kdWorkerTakeResults(w)); i++)
        pause1ms();
    return r;
}

static void testWorkerRequests(KdWorker *w)
{
    uint32_t ticket = kdWorkerSearch(w, KD_ASK_JAPANESE, "tabemono");
    KdResults *r = waitResults(w);
    CHECK(r && r->ticket == ticket && r->count == 1 && !r->failed);
    CHECK(r && strcmp(r->rows[0].head, "食べ物") == 0 && strcmp(r->rows[0].reading, "たべもの") == 0);
    CHECK(r && strcmp(r->rows[0].gloss, "food") == 0);
    kdResultsFree(r);
    kdWorkerSearch(w, KD_ASK_SPANISH, "comer");
    r = waitResults(w);
    CHECK(r && r->count == 1 && strcmp(r->rows[0].gloss, "comer, ingerir (un alimento)") == 0);
    kdResultsFree(r);
    kdWorkerSearch(w, KD_ASK_LOOKUP, "コーヒーを");
    r = waitResults(w);
    CHECK(r && r->count == 1 && strcmp(r->rows[0].head, "コーヒー") == 0 && strcmp(r->rows[0].reading, "珈琲") == 0);
    kdResultsFree(r);
    ticket = kdWorkerDetail(w, 1000, "de");
    KdDetail *d = NULL;
    for (int i = 0; i < 5000 && !(d = kdWorkerTakeDetail(w)); i++)
        pause1ms();
    CHECK(d && d->ticket == ticket && d->found && d->spanish.sense_count == 1 && d->examples.count == 1 &&
          d->examples.items[0].local.id == 31);
    kdDetailFree(d);
    for (int i = 0; i < 500; i++) {  // Only the last one is answered.
        ticket = kdWorkerSearch(w, i % 3 ? KD_ASK_JAPANESE : KD_ASK_ENGLISH, i % 2 ? "は" : "hashi");
        kdWorkerDetail(w, 1000 + i % 12 * 10, "en");
        if (i % 5 == 0)
            pause1ms();
    }
    r = waitResults(w);
    CHECK(r && r->ticket == ticket);
    kdResultsFree(r);
    CHECK(kdWorkerTakeResults(w) == NULL);
}

static void testWorkerHand(KdWorker *w)
{
    static KdInk ink;
    KdHandFound *f = NULL;
    ink.count = 0;
    kdInkBegin(&ink, 0, 0);
    kdInkAdd(&ink, 30, 30, 1);
    for (int i = 0; i < 20; i++)  // Only the last one is answered.
        kdWorkerHand(w, &ink);
    uint32_t ticket = kdWorkerHand(w, &ink);
    for (int i = 0; i < 5000 && !(f = kdWorkerTakeHand(w)); i++)
        pause1ms();
    CHECK(f && f->ticket == ticket && f->count == 1 && f->found[0] == 0x98DF);
    kdHandFoundFree(f);
    kdWorkerHand(w, &ink);  // Left pending.
}

static void testWorkerKanji(KdWorker *w)
{
    uint32_t ticket = kdWorkerKanji(w, 0x98DF);
    KdKanjiPage *p = NULL;
    KdKanjiIndex *index = NULL;
    KdKanjiFound *f = NULL;
    for (int i = 0; i < 5000 && !(p = kdWorkerTakeKanji(w)); i++)
        pause1ms();
    CHECK(p && p->ticket == ticket && p->found && p->drawing.count == 2 && p->word_count == 2);
    CHECK(p && strcmp(p->spanish.senses[0].glosses[0].text, "comida") == 0);
    kdKanjiPageFree(p);
    kdWorkerKanji(w, 'x');
    for (int i = 0; i < 5000 && !(p = kdWorkerTakeKanji(w)); i++)
        pause1ms();
    CHECK(p && !p->found);
    kdKanjiPageFree(p);
    kdWorkerIndex(w);
    for (int i = 0; i < 5000 && !(index = kdWorkerTakeIndex(w)); i++)
        pause1ms();
    CHECK(index && index->components.count == 4 && index->kanji_count == 2);
    if (index) {
        uint32_t list[2] = {0x6A4B, 0x98DF};
        kdKanjiSort(index->kanji, index->kanji_count, list, 2);
        CHECK(list[0] == 0x98DF && kdKanjiInfo(index->kanji, index->kanji_count, 0x6A4B)->strokes == 16);
        CHECK(!kdKanjiInfo(index->kanji, index->kanji_count, 'x') && !kdKanjiInfo(NULL, 0, 'x'));
    }
    kdKanjiIndexFree(index);
    kdWorkerReading(w, "taberu");
    for (int i = 0; i < 5000 && !(f = kdWorkerTakeReading(w)); i++)
        pause1ms();
    CHECK(f && f->count == 1 && f->found[0] == 0x98DF);
    kdKanjiFoundFree(f);
    kdWorkerReading(w, "ショク");
    f = NULL;
    for (int i = 0; i < 5000 && !(f = kdWorkerTakeReading(w)); i++)
        pause1ms();
    CHECK(f && f->count == 1);
    kdKanjiFoundFree(f);
}

void testWorker(void)
{
    const char *const FILES[KD_PACKAGES] = {"kd2-core-20261201.db", "kd2-examples-20261201.db", "kd2-spanish-20261201.db"};
    const char *const NONE[KD_PACKAGES] = {"missing.db", NULL, ""};
    KdDbStatus status[KD_PACKAGES];
    KdWorker *w = kdWorkerNew(FIXTURES, FILES);
    CHECK(w != NULL);
    while (!kdWorkerStatus(w, status))
        pause1ms();
    CHECK(status[0] == KD_DB_OK && status[1] == KD_DB_OK && status[2] == KD_DB_OK && kdWorkerDb(w, KD_PACKAGE_CORE) != NULL);
    testWorkerRequests(w);
    testWorkerKanji(w);
    testWorkerHand(w);
    kdWorkerIndex(w);
    kdWorkerSearch(w, KD_ASK_ENGLISH, "eat");
    kdWorkerFree(w);  // With work pending.
    w = kdWorkerNew(FIXTURES, NONE);
    kdWorkerSearch(w, KD_ASK_JAPANESE, "は");
    KdResults *r = waitResults(w);
    CHECK(r && r->failed && r->count == 0);
    kdResultsFree(r);
    CHECK(kdWorkerStatus(w, status) && status[0] == KD_DB_MISSING && kdWorkerDb(w, KD_PACKAGE_CORE) == NULL);
    kdWorkerFree(w);
    kdWorkerFree(NULL);
}
