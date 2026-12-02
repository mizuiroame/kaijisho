// The dictionary files of a release (GitHub's answer about the latest one, as updaterelease.h reads it): assets named
// kd<FORMAT>-<package>-<YYYYMMDD>.db.zst, the databases compressed with zstd. GitHub's list of assets is the manifest:
// each one's address, size and "digest" (the SHA-256 of the .zst). Pure, tested on the PC.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "kd_db.h"
#include "kd_files.h"
#include "update.h"

#define DATA_PACKAGES KD_PACKAGES             // By KdPackage: the Spanish one is never published, so never there.
#define DATA_PACKED_MAX (400ll * 1024 * 1024)  // A .zst is never bigger.
#define DATA_UNPACKED_MAX (512ll * 1024 * 1024) // Nor a database.
#define DATA_DATE_SIZE 9                      // YYYYMMDD and the NUL.
#define DATA_GET_NEW "0"                      // As an installed date: not there, but to be downloaded.

typedef struct {
    char name[KD_FILE_NAME_MAX];  // "kd2-core-20261201.db.zst"; "" when the release has none of this package.
    char url[UPDATE_URL_MAX];     // Always this release's own file.
    char sha256[UPDATE_HEX_SIZE];
    int64_t size;                 // Of the .zst.
    char date[DATA_DATE_SIZE];
} DataAsset;

typedef struct {
    char tag[UPDATE_TAG_MAX];
    DataAsset assets[DATA_PACKAGES];  // By KdPackage (core, examples, names).
    int other_format;                 // The newest format of the files there for another KaiJisho; 0 if none.
} DataRelease;

// What a name says: its format, package and date. False for any other name (and for the Spanish package).
bool dataAssetName(const char *name, int *format, KdPackage *package, char date[DATA_DATE_SIZE]);

// Reads the release's dictionary files of this version's format (KD_FORMAT) for repo ("kaijisho"). A file is left
// out if its address isn't the release's own (updateUrlOk), it has no SHA-256, or its size is out of bounds; of two
// of a package, the newer is kept. False if the answer isn't a usable release (no x.y.z tag, a pre-release).
bool dataReadRelease(const char *json, const char *repo, DataRelease *out);

// The date in an installed database's name ("kd2-core-20261201.db"), or "" for none.
void dataInstalledDate(const char *file, char date[DATA_DATE_SIZE]);

// Which packages to download: those the release has that are newer than what's installed (installed: the date of
// a usable file of each package, "" without one). The names are optional: wanted only when installed, or when their
// date is DATA_GET_NEW. Its total size, 0 when nothing is newer.
int64_t dataWanted(const DataRelease *release, const char installed[DATA_PACKAGES][DATA_DATE_SIZE],
                   bool want[DATA_PACKAGES]);
