// SPDX-License-Identifier: AGPL-3.0-or-later
// Downloading the dictionary from the app: Settings > Data and the screen without a dictionary ask datafetch.h,
// and what it downloaded is put in place here, on the main thread, with the databases closed (console-open-files).
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "datafetch.h"
#include "lang.h"

#define MEGABYTE 1000000ll

static int megabytes(int64_t bytes)
{
    int64_t mb = (bytes + MEGABYTE / 2) / MEGABYTE;
    return mb < 1 ? 1 : (int)mb;
}

static void dashed(const char *date, char *out, size_t size)
{
    snprintf(out, size, "%.4s-%.2s-%.2s", date, date + 4, date + 6);
}

// The date of each package's file in use; "" where there's none that opens.
static void installedDates(const App *app, char out[DATA_PACKAGES][DATA_DATE_SIZE])
{
    for (int i = 0; i < DATA_PACKAGES; i++) {
        out[i][0] = 0;
        if (app->opened && app->status[i] == KD_DB_OK)
            dataInstalledDate(app->files[i], out[i]);
    }
}

// The bytes there are to download: what the release has that's newer than what's in use.
static int64_t newer(const App *app, bool want[DATA_PACKAGES])
{
    char installed[DATA_PACKAGES][DATA_DATE_SIZE];
    installedDates(app, installed);
    return app->data_known ? dataWanted(&app->data_release, (const char(*)[DATA_DATE_SIZE])installed, want) : 0;
}

void appDataStart(App *app)
{
    dataFetchInit(app->data_folder);
}

void appDataStop(void)
{
    dataFetchExit();
}

static void keep(App *app, const DataRelease *release)
{
    app->data_release = *release;
    app->data_known = true;
}

void appDataOffer(App *app, const DataRelease *release)
{
    keep(app, release);
    bool want[DATA_PACKAGES];
    if (app->data_told || !app->opened || app->status[KD_PACKAGE_CORE] != KD_DB_OK || newer(app, want) == 0)
        return;
    app->data_told = true;
    appNotice(app, NOTICE_INFO, T("There's a newer dictionary: Settings > Data downloads it."));
}

// What a look found, said when it was asked for.
static void sayLooked(App *app)
{
    bool want[DATA_PACKAGES];
    if (!app->data_release.assets[KD_PACKAGE_CORE].name[0])
        appNotice(app, NOTICE_INFO, T("GitHub has no dictionary files for this version yet."));
    else if (newer(app, want) > 0)
        appNotice(app, NOTICE_INFO, T("There's a newer dictionary: Download gets it."));
    else
        appNotice(app, NOTICE_DONE, T("The dictionary is up to date."));
}

// The downloaded files, put in place of the old ones with every database closed; then they're opened.
static void install(App *app, const DataStatus *s)
{
    kdWorkerFree(app->worker);
    app->worker = NULL;
    bool ok = true;
    for (int i = 0; i < DATA_PACKAGES; i++)
        if (s->ready[i][0] && !kdFilesInstall(app->data_folder, s->ready[i]))
            ok = false;
    kdFilesRemoveParts(app->data_folder);
    app->data_manual = false;  // "In place" is all that's said.
    dataFetchTaken();
    appOpenData(app);
    if (ok)
        appNotice(app, NOTICE_DONE, T("The new dictionary is in place."));
    else
        appNotice(app, NOTICE_ERROR, T("The new dictionary couldn't be put in place on the SD card."));
}

void appDataTick(App *app)
{
    DataStatus s;
    dataFetchStatus(&s);
    if (s.serial == app->data_seen)
        return;
    app->data_seen = s.serial;
    if (s.known)
        keep(app, &s.release);
    bool manual = app->data_manual;
    switch (s.state) {
        case DATA_CHECKED:
            app->data_manual = false;
            if (manual)
                sayLooked(app);
            break;
        case DATA_CHECK_FAILED:
        case DATA_FAILED:
            app->data_manual = false;
            appNotice(app, NOTICE_ERROR, s.error);
            break;
        case DATA_CANCELLED: appNotice(app, NOTICE_INFO, T("The download was cancelled: nothing was changed.")); break;
        case DATA_READY: install(app, &s); break;
        default: break;
    }
}

void appDataLook(App *app)
{
    if (appDataBusy()) {
        appNotice(app, NOTICE_INFO, T("Already on it."));
        return;
    }
    app->data_manual = true;
    dataFetchCheck();
}

// names: also the proper names, when they aren't there yet.
static void download(App *app, bool names)
{
    if (appDataDownloading(NULL, NULL)) {
        appDataCancel(app);
        return;
    }
    if (appDataBusy()) {
        appNotice(app, NOTICE_INFO, T("Already on it."));
        return;
    }
    char installed[DATA_PACKAGES][DATA_DATE_SIZE];
    installedDates(app, installed);
    if (names && !installed[KD_PACKAGE_NAMES][0])
        snprintf(installed[KD_PACKAGE_NAMES], DATA_DATE_SIZE, "%s", DATA_GET_NEW);
    app->data_manual = true;  // Nothing newer, or nothing for this version: it's said.
    dataFetchDownload((const char(*)[DATA_DATE_SIZE])installed);
}

void appDataDownload(App *app)
{
    download(app, false);
}

void appDataGetNames(App *app)
{
    download(app, true);
}

bool appHasNames(const App *app)
{
    return app->opened && app->status[KD_PACKAGE_NAMES] == KD_DB_OK;
}

// The names' row in Settings > Data while they aren't there.
void appDataNamesValue(const App *app, char *out, size_t size)
{
    const DataAsset *names = &app->data_release.assets[KD_PACKAGE_NAMES];
    if (appDataDownloading(NULL, NULL))
        appDataDownloadValue(app, out, size);  // Its progress, and A cancels.
    else if (!app->data_known)
        snprintf(out, size, "%s", T("A looks and downloads"));
    else if (!names->name[0])
        snprintf(out, size, "%s", T("None for this version yet"));
    else
        snprintf(out, size, T("%d MB: A downloads"), megabytes(names->size));
}

void appDataCancel(App *app)
{
    (void)app;
    dataFetchCancel();
}

bool appDataBusy(void)
{
    DataStatus s;
    dataFetchStatus(&s);
    return s.state == DATA_CHECKING || s.state == DATA_DOWNLOADING;
}

bool appDataDownloading(int64_t *done, int64_t *total)
{
    DataStatus s;
    dataFetchStatus(&s);
    if (done)
        *done = s.done;
    if (total)
        *total = s.total;
    return s.state == DATA_DOWNLOADING;
}

void appDataLookValue(const App *app, char *out, size_t size)
{
    DataStatus s;
    dataFetchStatus(&s);
    bool want[DATA_PACKAGES];
    char date[16];
    if (s.state == DATA_CHECKING)
        snprintf(out, size, "%s", T("Looking..."));
    else if (s.state == DATA_CHECK_FAILED)
        snprintf(out, size, "%s", T("Couldn't look: A tries again"));
    else if (!app->data_known)
        snprintf(out, size, "%s", T("A looks now"));
    else if (!app->data_release.assets[KD_PACKAGE_CORE].name[0])
        snprintf(out, size, "%s", T("None for this version yet"));
    else if (newer(app, want) > 0) {
        int first = 0;
        while (first < DATA_PACKAGES - 1 && !want[first])
            first++;
        dashed(app->data_release.assets[first].date, date, sizeof(date));
        snprintf(out, size, T("Of %s: Download gets it"), date);
    } else
        snprintf(out, size, "%s", T("Up to date"));
}

void appDataDownloadValue(const App *app, char *out, size_t size)
{
    int64_t done, total;
    bool want[DATA_PACKAGES];
    if (appDataDownloading(&done, &total)) {
        if (total > 0)
            snprintf(out, size, T("%d of %d MB: A cancels"), done / MEGABYTE > 0 ? (int)(done / MEGABYTE) : 0,
                     megabytes(total));
        else
            snprintf(out, size, "%s", T("Looking..."));
    } else if (!app->data_known) {
        snprintf(out, size, "%s", T("A looks and downloads"));
    } else {
        int64_t bytes = newer(app, want);
        if (bytes > 0)
            snprintf(out, size, T("%d MB: A downloads"), megabytes(bytes));
        else
            snprintf(out, size, "%s", T("Nothing new"));
    }
}

void appDataButton(const App *app, char *out, size_t size)
{
    bool want[DATA_PACKAGES];
    int64_t bytes = newer(app, want);
    if (bytes > 0)
        snprintf(out, size, T("Download the dictionary (%d MB)"), megabytes(bytes));
    else
        snprintf(out, size, "%s", T("Download the dictionary"));
}
