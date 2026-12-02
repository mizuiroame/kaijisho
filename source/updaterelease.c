// SPDX-License-Identifier: AGPL-3.0-or-later
#include "updaterelease.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <jansson.h>

static const char *text(const json_t *object, const char *name)
{
    const json_t *item = json_object_get(object, name);
    return json_is_string(item) ? json_string_value(item) : NULL;
}

#define DATA_PREFIX "kaijisho-data"
#define DATA_DATE_DIGITS 8
#define DATA_FORMAT_MAX 99

int updateDataFormat(const char *name)
{
    if (!name || strncmp(name, DATA_PREFIX, sizeof(DATA_PREFIX) - 1) != 0)
        return 0;
    const char *at = name + sizeof(DATA_PREFIX) - 1;
    size_t digits = strspn(at, "0123456789");
    int format = digits ? atoi(at) : 1;
    if (digits > 2 || format < 1 || format > DATA_FORMAT_MAX || at[digits] != '-')
        return 0;
    at += digits + 1;
    if (strspn(at, "0123456789") != DATA_DATE_DIGITS || strcmp(at + DATA_DATE_DIGITS, ".zip") != 0)
        return 0;
    return format;
}

// The release's data zip, if it has one: its name and format.
static void readData(const json_t *assets, UpdateRelease *out)
{
    for (size_t i = 0; json_is_array(assets) && i < json_array_size(assets); i++) {
        const char *name = text(json_array_get(assets, i), "name");
        int format = updateDataFormat(name);
        if (format && strlen(name) < sizeof(out->data_zip)) {
            out->data_format = format;
            snprintf(out->data_zip, sizeof(out->data_zip), "%s", name);
            return;
        }
    }
}

bool updateReadRelease(const char *json, const char *repo, const char *nro_name, UpdateRelease *out)
{
    memset(out, 0, sizeof(*out));
    json_t *root = json ? json_loads(json, 0, NULL) : NULL;
    const char *tag = text(root, "tag_name");
    bool ok = json_is_object(root) && tag && strlen(tag) < sizeof(out->tag) && updateIsNewer(tag, "0.0.0") &&
              !json_is_true(json_object_get(root, "prerelease")) && !json_is_true(json_object_get(root, "draft"));
    const json_t *asset = NULL;
    if (ok) {
        const json_t *assets = json_object_get(root, "assets");
        for (size_t i = 0; json_is_array(assets) && i < json_array_size(assets); i++) {
            const json_t *each = json_array_get(assets, i);
            const char *name = text(each, "name");
            if (json_is_object(each) && name && strcmp(name, nro_name) == 0) {
                asset = each;
                break;
            }
        }
        ok = asset != NULL;
    }
    if (ok) {
        const char *url = text(asset, "browser_download_url");
        const json_t *size = json_object_get(asset, "size");
        double bytes = json_is_number(size) ? json_number_value(size) : 0;
        ok = updateUrlOk(url, repo, tag, nro_name) && updateDigest(text(asset, "digest"), out->sha256) && bytes > 0 &&
             bytes <= UPDATE_NRO_MAX;
        if (ok) {
            readData(json_object_get(root, "assets"), out);
            snprintf(out->tag, sizeof(out->tag), "%s", tag);
            snprintf(out->url, sizeof(out->url), "%s", url);
            out->size = (int64_t)bytes;
        }
    }
    json_decref(root);
    if (!ok)
        memset(out, 0, sizeof(*out));
    return ok;
}
