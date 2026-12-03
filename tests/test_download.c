// Downloading the dictionary from the app, without a network: the release's data files (datarelease.c), the
// writer that unpacks a .zst as it comes (datawrite.c) and the swap of the files in the data folder (kd_files.c).
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zstd.h>

#include "check.h"
#include "datarelease.h"
#include "datawrite.h"
#include "kd_files.h"
#include "kd_sha256.h"
#include "update.h"
#include "updaterelease.h"

#define DL "download_test"
#define PART DL "/kd2-core-20261215.db.part"
#define SITE "https://github.com/mizuiroame/kaijisho/releases/download/v1.0.0/"
#define SHA "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define ASSET(name, url, digest, size) \
    "{\"name\":\"" name "\",\"size\":" size ",\"digest\":\"" digest "\",\"browser_download_url\":\"" url "\"}"
#define GOOD(name) ASSET(name, SITE name, "sha256:" SHA, "30000000")
#define RELEASE(assets) "{\"tag_name\":\"v1.0.0\",\"assets\":[" assets "]}"

static bool readRelease(const char *json, DataRelease *out)
{
    return dataReadRelease(json, "kaijisho", out);
}

static void testSha256(void)
{
    static const struct {
        const char *text, *hex;
    } CASES[] = {
        {"", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
        {"abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
        {"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
         "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"},
    };
    char hex[KD_SHA256_HEX];
    for (size_t i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++) {
        KdSha256 s;
        kdSha256Init(&s);
        for (const char *c = CASES[i].text; *c; c++)  // A byte at a time: the blocks fill across calls.
            kdSha256Update(&s, c, 1);
        kdSha256Hex(&s, hex);
        CHECK(strcmp(hex, CASES[i].hex) == 0);
    }
    static char million[1000000];
    memset(million, 'a', sizeof(million));
    KdSha256 s;
    kdSha256Init(&s);
    kdSha256Update(&s, million, sizeof(million));
    kdSha256Hex(&s, hex);
    CHECK(strcmp(hex, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0") == 0);
}

static void testNames(void)
{
    int format;
    KdPackage package;
    char date[DATA_DATE_SIZE];
    CHECK(dataAssetName("kd2-core-20261201.db.zst", &format, &package, date) && format == 2 &&
          package == KD_PACKAGE_CORE && !strcmp(date, "20261201"));
    CHECK(dataAssetName("kd12-examples-20270101.db.zst", &format, &package, date) && format == 12 &&
          package == KD_PACKAGE_EXAMPLES);
    CHECK(!dataAssetName("kd2-spanish-20261201.db.zst", &format, &package, date));  // Never published.
    CHECK(!dataAssetName("kd2-core-20261201.db", &format, &package, date));
    CHECK(!dataAssetName("kd2-core-20261201.db.zst.exe", &format, &package, date));
    CHECK(!dataAssetName("kd2-core-2026120.db.zst", &format, &package, date));
    CHECK(!dataAssetName("kd-core-20261201.db.zst", &format, &package, date));  // The first format: not downloaded.
    CHECK(!dataAssetName("kd0-core-20261201.db.zst", &format, &package, date));
    CHECK(!dataAssetName("kd2-core-20261201.db.zst/../x", &format, &package, date));
    CHECK(!dataAssetName("kd2-corex-20261201.db.zst", &format, &package, date));
    CHECK(!dataAssetName("kaijisho-data2-20261201.zip", &format, &package, date) && !dataAssetName(NULL, &format, &package, date));
}

static void testReleases(void)
{
    DataRelease r;
    CHECK(readRelease(RELEASE(GOOD("kd2-core-20261215.db.zst") "," GOOD("kd2-examples-20261215.db.zst") ","
                              GOOD("KaiJisho.nro")), &r));
    CHECK(!strcmp(r.tag, "v1.0.0") && !strcmp(r.assets[0].name, "kd2-core-20261215.db.zst") && r.assets[0].size == 30000000);
    CHECK(!strcmp(r.assets[0].url, SITE "kd2-core-20261215.db.zst") && !strcmp(r.assets[0].sha256, SHA));
    CHECK(!strcmp(r.assets[1].date, "20261215") && r.other_format == 0);
    // Others' names, another format, no digest, another address, sizes out of bounds: left out.
    CHECK(readRelease(RELEASE(GOOD("kd2-spanish-20261215.db.zst") "," GOOD("kd3-core-20270101.db.zst") ","
                              ASSET("kd2-core-20261215.db.zst", SITE "kd2-core-20261215.db.zst", "", "100") ","
                              ASSET("kd2-examples-20261215.db.zst", "https://evil.example/kd2-examples-20261215.db.zst",
                                    "sha256:" SHA, "100")), &r));
    CHECK(r.assets[0].name[0] == 0 && r.assets[1].name[0] == 0 && r.other_format == 3);
    CHECK(readRelease(RELEASE(ASSET("kd2-core-20261215.db.zst", SITE "kd2-core-20261215.db.zst", "sha256:" SHA, "0") ","
                              ASSET("kd2-examples-20261215.db.zst", SITE "kd2-examples-20261215.db.zst", "sha256:" SHA,
                                    "419430401")), &r));
    CHECK(r.assets[0].name[0] == 0 && r.assets[1].name[0] == 0);
    CHECK(readRelease(RELEASE(ASSET("kd2-core-20261215.db.zst", SITE "kd2-core-20261216.db.zst", "sha256:" SHA, "9")), &r));
    CHECK(r.assets[0].name[0] == 0);  // The address of another file.
    CHECK(readRelease(RELEASE(ASSET("kd2-core-20261215.db.zst",
                                    "https://github.com/mizuiroame/kaijisho/releases/download/v0.9.0/kd2-core-20261215.db.zst",
                                    "sha256:" SHA, "9")), &r));
    CHECK(r.assets[0].name[0] == 0);  // Of another release.
    // Of two of a package, the newer.
    CHECK(readRelease(RELEASE(GOOD("kd2-core-20261215.db.zst") "," GOOD("kd2-core-20270101.db.zst") ","
                              GOOD("kd2-core-20261201.db.zst")), &r));
    CHECK(!strcmp(r.assets[0].date, "20270101"));
    CHECK(readRelease(RELEASE(GOOD("KaiJisho.nro")), &r) && r.assets[0].name[0] == 0);  // No data: still a release.
    CHECK(!readRelease("{\"tag_name\":\"v1.0.0\",\"prerelease\":true,\"assets\":[" GOOD("kd2-core-20261215.db.zst") "]}", &r));
    CHECK(!readRelease("{\"tag_name\":\"nightly\",\"assets\":[]}", &r) && !readRelease("[", &r) && !readRelease(NULL, &r));
    CHECK(!readRelease("{\"tag_name\":\"v1.0.0\",\"assets\":{\"name\":1}}", &r) || r.assets[0].name[0] == 0);
}

// The test build's server on the PC: its addresses are taken, GitHub's then aren't.
static void testSite(void)
{
    char url[UPDATE_URL_MAX];
    CHECK(updateLatestUrl("kaijisho", url, sizeof(url)) &&
          !strcmp(url, "https://api.github.com/repos/mizuiroame/kaijisho/releases/latest"));
    updateSetSite("http://192.168.0.10:8099");
    CHECK(updateLatestUrl("kaijisho", url, sizeof(url)) &&
          !strcmp(url, "http://192.168.0.10:8099/repos/mizuiroame/kaijisho/releases/latest"));
    CHECK(updateUrlOk("http://192.168.0.10:8099/mizuiroame/kaijisho/releases/download/v1.0.0/a.zst", "kaijisho", "v1.0.0",
                      "a.zst"));
    CHECK(!updateUrlOk(SITE "a.zst", "kaijisho", "v1.0.0", "a.zst"));
    // What tools/data_test_server.py serves (tests/data-test-release.json, with http://PC-IP:8099 for the address):
    // the download reads its files, and the daily check takes it as this version's release.
    static char json[8192];
    FILE *f = fopen("../data-test-release.json", "rb");
    size_t n = f ? fread(json, 1, sizeof(json) - 1, f) : 0;
    if (f)
        fclose(f);
    json[n] = 0;
    updateSetSite("http://PC-IP:8099/");
    DataRelease data;
    UpdateRelease release;
    CHECK(n > 0 && dataReadRelease(json, "kaijisho", &data) && !strcmp(data.assets[0].name, "kd2-core-20261201.db.zst"));
    CHECK(data.assets[0].size == 25175246 && data.assets[1].name[0] && data.other_format == 0);
    CHECK(updateReadRelease(json, "kaijisho", "KaiJisho.nro", &release) && !updateIsNewer(release.tag, "0.3.0"));
    updateSetSite(NULL);
    CHECK(!dataReadRelease(json, "kaijisho", &data) || data.assets[0].name[0] == 0);  // Not GitHub's addresses.
    CHECK(updateUrlOk(SITE "a.zst", "kaijisho", "v1.0.0", "a.zst"));
    CHECK(!updateLatestUrl("kaijisho", url, 20));
}

static void testWanted(void)
{
    DataRelease r;
    CHECK(readRelease(RELEASE(GOOD("kd2-core-20261215.db.zst") "," ASSET("kd2-examples-20261215.db.zst",
                                    SITE "kd2-examples-20261215.db.zst", "sha256:" SHA, "1000")), &r));
    char none[DATA_PACKAGES][DATA_DATE_SIZE] = {"", ""}, old[DATA_PACKAGES][DATA_DATE_SIZE] = {"20261201", "20261215"};
    char same[DATA_PACKAGES][DATA_DATE_SIZE] = {"20261215", "20261215"};
    bool want[DATA_PACKAGES];
    CHECK(dataWanted(&r, none, want) == 30001000 && want[0] && want[1]);
    CHECK(dataWanted(&r, old, want) == 30000000 && want[0] && !want[1]);
    CHECK(dataWanted(&r, same, want) == 0 && !want[0] && !want[1]);
    char date[DATA_DATE_SIZE];
    dataInstalledDate("kd2-core-20261201.db", date);
    CHECK(!strcmp(date, "20261201"));
    dataInstalledDate("", date);
    CHECK(date[0] == 0);
    dataInstalledDate("kd2-core-2026.db", date);
    CHECK(date[0] == 0);
}

// --- The writer ---

static unsigned char *readAll(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    unsigned char *data = NULL;
    *size = 0;
    if (f && fseek(f, 0, SEEK_END) == 0) {
        long n = ftell(f);
        data = n > 0 ? malloc((size_t)n) : NULL;
        rewind(f);
        *size = data && fread(data, 1, (size_t)n, f) == (size_t)n ? (size_t)n : 0;
    }
    if (f)
        fclose(f);
    return data;
}

static unsigned char *pack(const unsigned char *data, size_t size, bool with_size, size_t *packed)
{
    size_t cap = ZSTD_compressBound(size);
    unsigned char *out = malloc(cap);
    ZSTD_CCtx *c = ZSTD_createCCtx();
    ZSTD_CCtx_setParameter(c, ZSTD_c_contentSizeFlag, with_size ? 1 : 0);
    ZSTD_CCtx_setParameter(c, ZSTD_c_checksumFlag, 1);  // As tools/make_manifest.py writes them.
    ZSTD_inBuffer in = {data, size, 0};
    ZSTD_outBuffer o = {out, cap, 0};
    if (with_size)
        ZSTD_CCtx_setPledgedSrcSize(c, size);
    size_t left;
    do
        left = ZSTD_compressStream2(c, &o, &in, ZSTD_e_end);
    while (left && !ZSTD_isError(left));
    ZSTD_freeCCtx(c);
    *packed = o.pos;
    return out;
}

static void hexOf(const unsigned char *data, size_t size, char out[KD_SHA256_HEX])
{
    KdSha256 s;
    kdSha256Init(&s);
    kdSha256Update(&s, data, size);
    kdSha256Hex(&s, out);
}

static bool exists(const char *path)
{
    return access(path, F_OK) == 0;
}

// Sends packed in pieces of step bytes (the last ones up to stop); the result of the end, or -1 if cancelled.
static int send(const unsigned char *packed, size_t size, const char *sha, int64_t announced, int64_t room, size_t step,
                size_t stop)
{
    DataWriter *w = dataWriterOpen(PART, sha, announced, room);
    if (!w)
        return -2;
    bool going = true;
    for (size_t at = 0; at < size && at < stop && going; at += step)
        going = dataWriterPut(w, packed + at, at + step <= size ? step : size - at);
    if (stop < size) {
        CHECK(dataWriterSize(w) > 0);
        dataWriterAbort(w);
        return -1;
    }
    return (int)dataWriterFinish(w);
}

static void testWriter(void)
{
    size_t size, packed_size, loose_size;
    unsigned char *db = readAll(FIXTURES "/kd2-core-20261201.db", &size);
    CHECK(db != NULL);
    if (!db)
        return;
    unsigned char *packed = pack(db, size, true, &packed_size), *loose = pack(db, size, false, &loose_size);
    char sha[KD_SHA256_HEX], loose_sha[KD_SHA256_HEX], bad[KD_SHA256_HEX];
    hexOf(packed, packed_size, sha);
    hexOf(loose, loose_size, loose_sha);
    snprintf(bad, sizeof(bad), "%s", sha);
    bad[0] = bad[0] == '0' ? '1' : '0';
    mkdir(DL, 0777);
    int64_t n = (int64_t)packed_size;

    CHECK(send(packed, packed_size, sha, n, -1, 1000, packed_size) == DATA_WRITE_OK);
    size_t got_size;
    unsigned char *got = readAll(PART, &got_size);
    CHECK(got && got_size == size && memcmp(got, db, size) == 0 && kdFileUsable(PART));
    free(got);
    CHECK(send(packed, packed_size, sha, n, -1, 1, packed_size) == DATA_WRITE_OK);  // A byte at a time.
    CHECK(send(packed, packed_size, bad, n, -1, 4096, packed_size) == DATA_WRITE_CHECKSUM && !exists(PART));
    CHECK(send(loose, loose_size, loose_sha, (int64_t)loose_size, -1, 4096, loose_size) == DATA_WRITE_NO_SIZE &&
          !exists(PART));
    CHECK(send(packed, packed_size, sha, n - 1, -1, 4096, packed_size) == DATA_WRITE_TOO_BIG && !exists(PART));
    CHECK(send(packed, packed_size, sha, n, (int64_t)size - 1, 4096, packed_size) == DATA_WRITE_NO_ROOM && !exists(PART));
    CHECK(send(packed, packed_size - 7, sha, n, -1, 4096, packed_size) == DATA_WRITE_DAMAGED && !exists(PART));  // Cut.
    CHECK(send(packed, packed_size, sha, n, -1, 4096, packed_size / 2) == -1 && !exists(PART));  // Cancelled.
    unsigned char *broken = malloc(packed_size);
    memcpy(broken, packed, packed_size);
    broken[packed_size / 2] ^= 0x5A;
    hexOf(broken, packed_size, bad);  // The digest of the damaged file: only zstd can tell.
    CHECK(send(broken, packed_size, bad, n, -1, 4096, packed_size) == DATA_WRITE_DAMAGED && !exists(PART));
    memcpy(broken, "nope", 4);
    hexOf(broken, packed_size, bad);
    CHECK(send(broken, packed_size, bad, n, -1, 4096, packed_size) == DATA_WRITE_DAMAGED && !exists(PART));
    free(broken);
    // Two frames: the second isn't the database's.
    unsigned char *twice = malloc(2 * packed_size);
    memcpy(twice, packed, packed_size);
    memcpy(twice + packed_size, packed, packed_size);
    hexOf(twice, 2 * packed_size, bad);
    CHECK(send(twice, 2 * packed_size, bad, 2 * n, -1, 4096, 2 * packed_size) == DATA_WRITE_TOO_BIG && !exists(PART));
    free(twice);
    // Whole and right, but not a database of this version.
    db[63] = KD_FORMAT + 1;
    free(packed);
    packed = pack(db, size, true, &packed_size);
    hexOf(packed, packed_size, sha);
    CHECK(send(packed, packed_size, sha, (int64_t)packed_size, -1, 4096, packed_size) == DATA_WRITE_UNUSABLE && !exists(PART));
    // A new install has no data folder yet: the writer makes it (only that last folder).
    remove(DL "/fresh/x.part");
    rmdir(DL "/fresh");
    DataWriter *fresh = dataWriterOpen(DL "/fresh/x.part", sha, 10, -1);
    CHECK(fresh != NULL && exists(DL "/fresh/x.part"));
    if (fresh)
        dataWriterAbort(fresh);
    CHECK(!exists(DL "/fresh/x.part"));
    rmdir(DL "/fresh");
    CHECK(dataWriterOpen(DL "/no/such/folder/x.part", sha, 10, -1) == NULL);
    free(packed);
    free(loose);
    free(db);
}

// --- The data folder ---

static void touchFile(const char *name)
{
    char path[256];
    snprintf(path, sizeof(path), DL "/%s", name);
    FILE *f = fopen(path, "wb");
    if (f) {
        fputs(name, f);
        fclose(f);
    }
}

static bool there(const char *name)
{
    char path[256];
    snprintf(path, sizeof(path), DL "/%s", name);
    return exists(path);
}

static void emptyFolder(void)
{
    DIR *d = opendir(DL);
    for (struct dirent *e; d && (e = readdir(d)) != NULL;) {
        char path[512];
        snprintf(path, sizeof(path), DL "/%s", e->d_name);
        if (e->d_name[0] != '.')
            remove(path);
    }
    if (d)
        closedir(d);
}

static void testInstall(void)
{
    static const char *const KEPT[] = {
        "kd2-examples-20261201.db", "kd2-spanish-20261201.db", "kd2-core-20261201.db.bak", "kd2-corex-20261201.db",
        "my-kd2-core-20261201.db", "kd2-core-20261216.db",  "kd2-core-2026120.db",      "notes.txt",
        "kd2-examples-20261201.db.zst", "kd2-core-20261215.db.part.txt",
    };
    static const char *const GONE[] = {"kd2-core-20261201.db", "kd-core-20260101.db", "kd1-core-20261130.db"};
    mkdir(DL, 0777);
    emptyFolder();
    for (size_t i = 0; i < sizeof(KEPT) / sizeof(KEPT[0]); i++)
        touchFile(KEPT[i]);
    for (size_t i = 0; i < sizeof(GONE) / sizeof(GONE[0]); i++)
        touchFile(GONE[i]);
    CHECK(!kdFilesInstall(DL, "kd2-core-20261215.db"));  // No .part: nothing changes.
    CHECK(there("kd2-core-20261201.db"));
    touchFile("kd2-core-20261215.db.part");
    touchFile("kd2-core-20261215.db");  // Left by an earlier time: replaced.
    CHECK(kdFilesInstall(DL, "kd2-core-20261215.db"));
    CHECK(there("kd2-core-20261215.db") && !there("kd2-core-20261215.db.part"));
    for (size_t i = 0; i < sizeof(KEPT) / sizeof(KEPT[0]); i++)
        CHECK(there(KEPT[i]));
    for (size_t i = 0; i < sizeof(GONE) / sizeof(GONE[0]); i++)
        CHECK(!there(GONE[i]));
    CHECK(!kdFilesInstall(DL, "../kd2-core-20261215.db") && !kdFilesInstall(DL, "kd2-core-20261215.db.zst"));
    CHECK(!kdFilesInstall(DL, "notes.txt") && !kdFilesInstall(DL, "kd2-spanish-20261201.db"));
    touchFile("kd2-examples-20261215.db.part");
    touchFile("kd-core-20261201.db.part");
    CHECK(kdFilesRemoveParts(DL) == 2 && there("kd2-core-20261215.db.part.txt") && !there("kd2-examples-20261215.db.part"));
    CHECK(kdFilesRemoveParts(DL "/none") == 0);
    emptyFolder();
}

void testDownload(void)
{
    testSha256();
    testNames();
    testReleases();
    testSite();
    testWanted();
    testWriter();
    testInstall();
}
