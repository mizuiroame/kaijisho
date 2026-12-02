// The dictionary's download from the app: asking the latest release for its data files (datarelease.h), and
// downloading the newer ones to .part files on a thread of its own (datawrite.h), with progress and a cancel.
// It never puts them in place: the app does, with its databases closed (kd_files.h, kdFilesInstall).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "datarelease.h"
#include "datawrite.h"

typedef enum {
    DATA_IDLE,          // Nothing asked since KaiJisho started.
    DATA_CHECKING,
    DATA_CHECKED,       // release says what there is.
    DATA_CHECK_FAILED,
    DATA_DOWNLOADING,
    DATA_READY,         // ready[] are whole .part files in the folder, for the app to put in place.
    DATA_FAILED,        // Nothing was changed.
    DATA_CANCELLED,     // Nothing was changed.
} DataState;

typedef struct {
    DataState state;
    DataRelease release;                         // From CHECKED on (and while downloading).
    bool known;                                  // release was read.
    int64_t done, total;                         // While DOWNLOADING: bytes of the .zst files.
    char ready[DATA_PACKAGES][KD_FILE_NAME_MAX]; // READY: the databases' names ("kd2-core-20261215.db"), or "".
    char error[256];                             // Why it failed, in the language in use.
    unsigned serial;                             // Counts changes.
} DataStatus;

// folder: where the databases are.
void dataFetchInit(const char *folder);
// Asks for the latest release's files. False if something is running.
bool dataFetchCheck(void);
// Asks again and downloads what's newer than installed (each package's usable file's date, "" without one).
// False if something is running.
bool dataFetchDownload(const char installed[DATA_PACKAGES][DATA_DATE_SIZE]);
// Stops a download: its .part files are removed.
void dataFetchCancel(void);
void dataFetchStatus(DataStatus *out);
// The app put the READY files in place (or couldn't): back to CHECKED.
void dataFetchTaken(void);
// Stops what's running and waits for it.
void dataFetchExit(void);
