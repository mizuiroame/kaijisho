// The update check's decisions (update.c, updaterelease.c), without a network, as in KaiCards: where KaiJisho
// runs from, which version is newer, what GitHub's answer allows, the swap of the .nro, and KaiJisho's own
// question: whether the new version needs dictionary files of another format.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "kd_db.h"
#include "update.h"
#include "updaterelease.h"

#define SHA "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define NRO_ASSET(url, digest) \
    "{\"name\":\"KaiJisho.nro\",\"size\":1234,\"digest\":\"" digest "\",\"browser_download_url\":\"" url "\"}"
#define RELEASE(tag, url, digest) "{\"tag_name\":\"" tag "\",\"assets\":[" NRO_ASSET(url, digest) "]}"
#define WITH_DATA(tag, data)                                                                                  \
    "{\"tag_name\":\"" tag "\",\"assets\":[{\"name\":\"" data "\",\"size\":28000000},"                       \
    "{\"name\":\"KaiJisho-with-data.zip\",\"size\":36000000}," NRO_ASSET(GOOD_URL, "sha256:" SHA) "]}"
#define GOOD_URL "https://github.com/mizuiroame/kaijisho/releases/download/v1.2.0/KaiJisho.nro"
#define NRO "update-test.nro"

static bool readRelease(const char *json, UpdateRelease *out)
{
    return updateReadRelease(json, "kaijisho", "KaiJisho.nro", out);
}

static bool writeFile(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    bool good = fputs(text, f) >= 0;
    return fclose(f) == 0 && good;
}

static bool fileIs(const char *path, const char *text)
{
    char got[64] = "";
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(got, 1, sizeof(got) - 1, f) : 0;
    if (f)
        fclose(f);
    got[n] = 0;
    return f && strcmp(got, text) == 0;
}

static void testPlaces(void)
{
    CHECK(updatePlaceOf("sdmc:/switch/kaijisho/KaiJisho.nro") == UPDATE_PLACE_LOOSE);
    CHECK(updatePlaceOf("sdmc:/switch/KaiJisho.nro") == UPDATE_PLACE_LOOSE);
    CHECK(updatePlaceOf("sdmc:/brewstore/apps/kaijisho/KaiJisho.nro") == UPDATE_PLACE_BREWSTORE);
    CHECK(updatePlaceOf("sdmc:/switch/../hbmenu.nro") == UPDATE_PLACE_UNKNOWN && updatePlaceOf(NULL) == UPDATE_PLACE_UNKNOWN);
    CHECK(updatePlaceOf("sdmc:/hbmenu.nro") == UPDATE_PLACE_UNKNOWN);
    CHECK(updatePlaceOf("sdmc:/switch/other.nro") == UPDATE_PLACE_UNKNOWN);  // Never another .nro.
    CHECK(updatePlaceOf("sdmc:/switch/kaijisho-test/KaiJisho-test.nro") == UPDATE_PLACE_UNKNOWN);
    CHECK(updatePlaceOf("sdmc:/KaiJisho.nro") == UPDATE_PLACE_UNKNOWN);
}

static void testVersions(void)
{
    CHECK(updateIsNewer("v1.2.0", "1.1.0") && updateIsNewer("1.10.0", "1.9.9") && updateIsNewer("v0.3.0", "0.2.0"));
    CHECK(!updateIsNewer("v1.1.0", "1.1.0") && !updateIsNewer("v2.0.0-rc1", "1.1.0") && !updateIsNewer("", "1.1.0"));
    CHECK(!updateIsNewer("v0.2.0", "0.3.0") && !updateIsNewer("v1.2", "1.1.0"));
    CHECK(updateDue(0, 1000000) && !updateDue(999999, 1000000) && updateDue(2000000, 1000000));
    CHECK(updateDue(1000000, 1000000 + UPDATE_EVERY_S) && !updateDue(1000000, 1000000 + UPDATE_EVERY_S - 1));
}

static void testReleases(void)
{
    UpdateRelease r;
    CHECK(readRelease(RELEASE("v1.2.0", GOOD_URL, "sha256:" SHA), &r) && r.size == 1234 && !strcmp(r.sha256, SHA));
    CHECK(r.data_format == 0 && r.data_zip[0] == 0);  // A release without data: nothing more is asked.
    CHECK(!readRelease(RELEASE("v1.2.0", "https://evil.example/KaiJisho.nro", "sha256:" SHA), &r));
    CHECK(!readRelease(RELEASE("v1.3.0", GOOD_URL, "sha256:" SHA), &r));  // Another tag's file.
    CHECK(!readRelease(RELEASE("v1.2.0", GOOD_URL, "md5:" SHA), &r) && !readRelease("[]", &r) && !readRelease("{", &r));
    CHECK(!readRelease("{\"tag_name\":\"v1.2.0\",\"prerelease\":true,\"assets\":[" NRO_ASSET(GOOD_URL, "sha256:" SHA)
                       "]}", &r));
    CHECK(readRelease(WITH_DATA("v1.2.0", "kaijisho-data2-20261201.zip"), &r) && r.data_format == 2);
    CHECK(!strcmp(r.data_zip, "kaijisho-data2-20261201.zip") && r.data_format == KD_FORMAT);  // This one reads it.
    CHECK(readRelease(WITH_DATA("v1.2.0", "kaijisho-data3-20270301.zip"), &r) && r.data_format == 3);
    CHECK(readRelease(WITH_DATA("v1.2.0", "kaijisho-data-20261201.zip"), &r) && r.data_format == 1);
    CHECK(readRelease(WITH_DATA("v1.2.0", "kaijisho-data3-2027.zip"), &r) && r.data_format == 0);
}

// GitHub's real answer for 0.2.0 (tests/release-v0.2.0.json, its fields that are read), as the update check gets it.
static void testRealRelease(void)
{
    FILE *f = fopen("../release-v0.2.0.json", "rb");
    static char json[16384];
    size_t n = f ? fread(json, 1, sizeof(json) - 1, f) : 0;
    if (f)
        fclose(f);
    json[n] = 0;
    UpdateRelease r;
    CHECK(n > 0 && readRelease(json, &r));
    CHECK(!strcmp(r.tag, "v0.2.0") && r.size == 19685748 && !strcmp(r.data_zip, "kaijisho-data2-20261201.zip"));
    CHECK(!strcmp(r.sha256, "cca36c09979eea66b4d7301d3f02756034d8077ccefe7ead07f8bfc489365bdd"));
    CHECK(r.data_format == KD_FORMAT && !updateIsNewer(r.tag, "0.3.0") && updateIsNewer(r.tag, "0.1.9"));
}

static void testDataNames(void)
{
    CHECK(updateDataFormat("kaijisho-data2-20261201.zip") == 2 && updateDataFormat("kaijisho-data-20261201.zip") == 1);
    CHECK(updateDataFormat("kaijisho-data12-20261201.zip") == 12);
    CHECK(!updateDataFormat("kaijisho-data0-20261201.zip") && !updateDataFormat("kaijisho-data123-20261201.zip"));
    CHECK(!updateDataFormat("kaijisho-data2-20261201.zip.exe") && !updateDataFormat("kaijisho-data2_20261201.zip"));
    CHECK(!updateDataFormat("KaiJisho-with-data.zip") && !updateDataFormat("") && !updateDataFormat(NULL));
}

static void testSwap(void)
{
    char fresh[UPDATE_PATH_MAX], old[UPDATE_PATH_MAX];
    CHECK(updateNewPath(NRO, fresh, sizeof(fresh)) && !strcmp(fresh, NRO ".new"));
    CHECK(updateOldPath(NRO, old, sizeof(old)) && !strcmp(old, NRO ".old"));
    CHECK(writeFile(NRO, "old") && writeFile(fresh, "newer") && updateSwap(NRO, fresh));
    CHECK(fileIs(NRO, "newer") && !fileIs(old, "old"));
    CHECK(!updateSwap(NRO, fresh));  // Nothing to put in place: the one there stays.
    CHECK(fileIs(NRO, "newer"));
    char tiny[8];
    CHECK(!updateNewPath(NRO, tiny, sizeof(tiny)));
    remove(NRO);
}

void testUpdate(void)
{
    testPlaces();
    testVersions();
    testReleases();
    testDataNames();
    testRealRelease();
    testSwap();
}
