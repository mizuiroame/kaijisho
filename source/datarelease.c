// SPDX-License-Identifier: AGPL-3.0-or-later
#include "datarelease.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <jansson.h>

#define DATE_DIGITS 8
#define FORMAT_DIGITS 2
#define PACKED_ENDING ".db.zst"
#define INSTALLED_ENDING ".db"

static const char *const PACKAGES[DATA_PACKAGES] = {"core", "examples", NULL, "names"};  // Never Spanish.

// "kd<format>-<package>-<date><ending>": its parts. False for any other name.
static bool parseName(const char *name, const char *ending, int *format, KdPackage *package, char date[DATA_DATE_SIZE])
{
    if (!name || strncmp(name, "kd", 2) != 0)
        return false;
    const char *at = name + 2;
    size_t digits = strspn(at, "0123456789");
    if (digits > FORMAT_DIGITS || at[digits] != '-')
        return false;
    *format = digits ? atoi(at) : 1;
    at += digits + 1;
    for (int i = 0; i < DATA_PACKAGES; i++) {
        size_t size = PACKAGES[i] ? strlen(PACKAGES[i]) : 0;
        if (!size || strncmp(at, PACKAGES[i], size) != 0 || at[size] != '-')
            continue;
        const char *day = at + size + 1;
        if (strspn(day, "0123456789") != DATE_DIGITS || strcmp(day + DATE_DIGITS, ending) != 0)
            return false;
        *package = (KdPackage)i;
        memcpy(date, day, DATE_DIGITS);
        date[DATE_DIGITS] = 0;
        return *format >= 1;
    }
    return false;
}

bool dataAssetName(const char *name, int *format, KdPackage *package, char date[DATA_DATE_SIZE])
{
    // The first format's files ("kd-core-…") were never published loose.
    return parseName(name, PACKED_ENDING, format, package, date) && name[2] != '-' && *format >= 2;
}

void dataInstalledDate(const char *file, char date[DATA_DATE_SIZE])
{
    int format;
    KdPackage package;
    if (!parseName(file, INSTALLED_ENDING, &format, &package, date))
        date[0] = 0;
}

static const char *text(const json_t *object, const char *name)
{
    const json_t *item = json_object_get(object, name);
    return json_is_string(item) ? json_string_value(item) : NULL;
}

// One asset of the release, kept in out if it's a usable file of this format, newer than the one kept.
static void readAsset(const json_t *asset, const char *repo, const char *tag, DataRelease *out)
{
    const char *name = text(asset, "name");
    int format;
    KdPackage package;
    char date[DATA_DATE_SIZE];
    if (!json_is_object(asset) || !dataAssetName(name, &format, &package, date) || strlen(name) >= KD_FILE_NAME_MAX)
        return;
    if (format != KD_FORMAT) {
        if (format > out->other_format)
            out->other_format = format;
        return;
    }
    DataAsset a = {.size = 0};
    const json_t *size = json_object_get(asset, "size");
    double bytes = json_is_number(size) ? json_number_value(size) : 0;
    const char *url = text(asset, "browser_download_url");
    if (!updateUrlOk(url, repo, tag, name) || !updateDigest(text(asset, "digest"), a.sha256) || bytes <= 0 ||
        bytes > (double)DATA_PACKED_MAX)
        return;
    DataAsset *kept = &out->assets[package];
    if (kept->name[0] && strcmp(kept->date, date) >= 0)
        return;
    snprintf(a.name, sizeof(a.name), "%s", name);
    snprintf(a.url, sizeof(a.url), "%s", url);
    snprintf(a.date, sizeof(a.date), "%s", date);
    a.size = (int64_t)bytes;
    *kept = a;
}

bool dataReadRelease(const char *json, const char *repo, DataRelease *out)
{
    memset(out, 0, sizeof(*out));
    json_t *root = json ? json_loads(json, 0, NULL) : NULL;
    const char *tag = text(root, "tag_name");
    bool ok = json_is_object(root) && tag && strlen(tag) < sizeof(out->tag) && updateIsNewer(tag, "0.0.0") &&
              !json_is_true(json_object_get(root, "prerelease")) && !json_is_true(json_object_get(root, "draft"));
    if (ok) {
        snprintf(out->tag, sizeof(out->tag), "%s", tag);
        const json_t *assets = json_object_get(root, "assets");
        for (size_t i = 0; json_is_array(assets) && i < json_array_size(assets); i++)
            readAsset(json_array_get(assets, i), repo, tag, out);
    }
    json_decref(root);
    if (!ok)
        memset(out, 0, sizeof(*out));
    return ok;
}

int64_t dataWanted(const DataRelease *release, const char installed[DATA_PACKAGES][DATA_DATE_SIZE],
                   bool want[DATA_PACKAGES])
{
    int64_t total = 0;
    for (int i = 0; i < DATA_PACKAGES; i++) {
        const DataAsset *a = &release->assets[i];
        bool optional = i == KD_PACKAGE_NAMES && !installed[i][0];
        want[i] = a->name[0] && !optional && (!installed[i][0] || strcmp(a->date, installed[i]) > 0);
        if (want[i])
            total += a->size;
    }
    return total;
}
