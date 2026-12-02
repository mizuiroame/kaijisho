// SPDX-License-Identifier: AGPL-3.0-or-later
#include "datafetch.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>

#include "kd_files.h"
#include "lang.h"
#include "net.h"

#define REPO "kaijisho"
#define ANSWER_MAX (512u * 1024)
#define ANSWER_TIMEOUT_S 30L
#define DOWNLOAD_STALL_S 30L       // A download with nothing coming this long has failed.
#define THREAD_STACK (512 * 1024)  // curl runs on it.
#define PATH_SIZE 1024
#define ROOM_SPARE (8ll * 1024 * 1024)  // Left free on the card, past the database.

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static DataStatus g_status;
static char g_folder[PATH_SIZE];
static char g_installed[DATA_PACKAGES][DATA_DATE_SIZE];
static pthread_t g_thread;
static bool g_started;            // The thread is to be joined (main thread only).
static bool g_network;            // A use of the network held (net.h counts its users).
static volatile bool g_cancel;    // Stops the download under way.
static volatile int64_t g_done;   // Its bytes so far.

static void setState(DataState state, const char *error)
{
    pthread_mutex_lock(&g_lock);
    g_status.state = state;
    snprintf(g_status.error, sizeof(g_status.error), "%s", error ? error : "");
    g_status.serial++;
    pthread_mutex_unlock(&g_lock);
}

static void setRelease(const DataRelease *release)
{
    pthread_mutex_lock(&g_lock);
    g_status.release = *release;
    g_status.known = true;
    pthread_mutex_unlock(&g_lock);
}

void dataFetchInit(const char *folder)
{
    snprintf(g_folder, sizeof(g_folder), "%s", folder ? folder : "");
    pthread_mutex_lock(&g_lock);
    memset(&g_status, 0, sizeof(g_status));
    pthread_mutex_unlock(&g_lock);
}

// The latest release's data files. False with why.
static bool askRelease(NetClient *net, DataRelease *release, char *why, size_t why_size)
{
    char url[UPDATE_URL_MAX];
    updateLatestUrl(REPO, url, sizeof(url));
    NetRequest request = {.url = url, .cancel = &g_cancel, .timeout_s = ANSWER_TIMEOUT_S, .accept_json = true};
    NetResponse r;
    if (!netFetchText(net, &request, ANSWER_MAX, &r)) {
        snprintf(why, why_size, "%s", r.error[0] ? r.error : T("GitHub couldn't be reached."));
        netResponseFree(&r);
        return false;
    }
    bool ok = dataReadRelease(r.data, REPO, release);
    netResponseFree(&r);
    if (!ok)
        snprintf(why, why_size, "%s", T("GitHub's answer about the latest version couldn't be used."));
    return ok;
}

static void *checkThread(void *arg)
{
    (void)arg;
    DataRelease release;
    char why[256];
    NetClient *net = netClientOpen();
    if (!net) {
        setState(DATA_CHECK_FAILED, T("The network can't be used."));
    } else if (!askRelease(net, &release, why, sizeof(why))) {
        setState(DATA_CHECK_FAILED, why);
    } else {
        setRelease(&release);
        setState(DATA_CHECKED, NULL);
    }
    netClientClose(net);
    return NULL;
}

// Bytes free on the card that holds path; -1 if it can't be told. As KaiVideo's downloads ask (statvfs).
static int64_t roomOn(const char *path)
{
    char root[16];
    const char *colon = strchr(path, ':');
    size_t len = colon ? (size_t)(colon - path) + 2 : 0;
    if (!len || len >= sizeof(root))
        snprintf(root, sizeof(root), "%s", path[0] == '/' ? "/" : ".");
    else
        snprintf(root, sizeof(root), "%.*s", (int)len, path);
    struct statvfs st;
    if (statvfs(root, &st) != 0)
        return -1;
    return (int64_t)st.f_bavail * (int64_t)st.f_bsize;
}

static bool toWriter(const void *data, size_t size, void *user)
{
    if (!dataWriterPut(user, data, size))
        return false;
    g_done += (int64_t)size;
    return true;
}

static const char *whyNot(DataWriteResult result)
{
    switch (result) {
        case DATA_WRITE_NO_ROOM: return T("There isn't enough room on the SD card for the dictionary.");
        case DATA_WRITE_CHECKSUM: return T("The download didn't match GitHub's checksum: nothing was changed.");
        case DATA_WRITE_CANT_WRITE: return T("The dictionary couldn't be written to the SD card: nothing was changed.");
        default: return T("The dictionary's file was damaged or wrong: nothing was changed.");
    }
}

// Downloads an asset to its .part. False with why (and no .part left).
static bool downloadOne(NetClient *net, const DataAsset *asset, char *why, size_t why_size)
{
    char part[PATH_SIZE];
    int n = snprintf(part, sizeof(part), "%s/%.*s.part", g_folder, (int)(strlen(asset->name) - 4), asset->name);
    int64_t room = roomOn(g_folder);
    DataWriter *w = n > 0 && (size_t)n < sizeof(part) ? dataWriterOpen(part, asset->sha256, asset->size,
                                                                          room < 0 ? -1 : room > ROOM_SPARE ? room - ROOM_SPARE : 0)
                                                        : NULL;
    if (!w) {
        snprintf(why, why_size, "%s", T("The dictionary couldn't be written to the SD card: nothing was changed."));
        return false;
    }
    // No limit on the whole download (a slow network may need minutes): only on silence.
    NetRequest request = {.url = asset->url, .cancel = &g_cancel, .stall_s = DOWNLOAD_STALL_S};
    char error[NET_ERROR_MAX] = "";
    bool fetched = netFetch(net, &request, toWriter, w, NULL, NULL, error, sizeof(error));
    if (!fetched || g_cancel) {
        dataWriterAbort(w);
        snprintf(why, why_size, "%s", error[0] ? error : T("The dictionary couldn't be downloaded."));
        return false;
    }
    DataWriteResult result = dataWriterFinish(w);
    if (result != DATA_WRITE_OK)
        snprintf(why, why_size, "%s", whyNot(result));
    return result == DATA_WRITE_OK;
}

// Downloads each package wanted; the .part files of all of them, or none.
static bool downloadAll(NetClient *net, const DataRelease *release, const bool want[DATA_PACKAGES], char *why,
                        size_t why_size)
{
    char names[DATA_PACKAGES][KD_FILE_NAME_MAX] = {"", ""};
    bool ok = true;
    for (int i = 0; i < DATA_PACKAGES && ok; i++) {
        if (!want[i])
            continue;
        const char *name = release->assets[i].name;
        snprintf(names[i], sizeof(names[i]), "%.*s", (int)(strlen(name) - 4), name);  // Without ".zst".
        ok = downloadOne(net, &release->assets[i], why, why_size);
        if (!ok)
            names[i][0] = 0;
    }
    if (!ok)
        kdFilesRemoveParts(g_folder);
    pthread_mutex_lock(&g_lock);
    memcpy(g_status.ready, names, sizeof(names));
    pthread_mutex_unlock(&g_lock);
    return ok;
}

static void *downloadThread(void *arg)
{
    (void)arg;
    DataRelease release;
    bool want[DATA_PACKAGES];
    char why[256];
    NetClient *net = netClientOpen();
    kdFilesRemoveParts(g_folder);  // Left by an earlier time.
    // Asked again: the addresses and checksums come fresh, not from a look made hours ago.
    if (!net) {
        setState(DATA_FAILED, T("The network can't be used."));
    } else if (!askRelease(net, &release, why, sizeof(why))) {
        setState(DATA_FAILED, why);
    } else {
        setRelease(&release);
        int64_t total = dataWanted(&release, (const char(*)[DATA_DATE_SIZE])g_installed, want);
        pthread_mutex_lock(&g_lock);
        g_status.total = total;
        pthread_mutex_unlock(&g_lock);
        bool ok = total > 0 && downloadAll(net, &release, want, why, sizeof(why));
        if (total == 0)
            setState(DATA_CHECKED, NULL);  // Nothing newer: nothing to do.
        else
            setState(ok ? DATA_READY : g_cancel ? DATA_CANCELLED : DATA_FAILED, ok || g_cancel ? NULL : why);
    }
    netClientClose(net);
    return NULL;
}

static bool busy(void)
{
    pthread_mutex_lock(&g_lock);
    bool running = g_status.state == DATA_CHECKING || g_status.state == DATA_DOWNLOADING;
    pthread_mutex_unlock(&g_lock);
    return running;
}

static bool start(void *(*run)(void *), DataState state)
{
    DataState failed = state == DATA_CHECKING ? DATA_CHECK_FAILED : DATA_FAILED;
    if (busy())
        return false;
    if (g_started) {  // The last one ended: join it before the next.
        pthread_join(g_thread, NULL);
        g_started = false;
    }
    if (!g_network)
        g_network = netInit();  // Only when the user asks for it.
    if (!g_network) {
        setState(failed, T("The network can't be used."));
        return false;
    }
    g_cancel = false;
    g_done = 0;
    pthread_mutex_lock(&g_lock);
    g_status.total = 0;
    memset(g_status.ready, 0, sizeof(g_status.ready));
    pthread_mutex_unlock(&g_lock);
    setState(state, NULL);
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, THREAD_STACK);
    g_started = pthread_create(&g_thread, &attr, run, NULL) == 0;
    pthread_attr_destroy(&attr);
    if (!g_started)
        setState(failed, T("The network can't be used."));
    return g_started;
}

bool dataFetchCheck(void)
{
    return start(checkThread, DATA_CHECKING);
}

bool dataFetchDownload(const char installed[DATA_PACKAGES][DATA_DATE_SIZE])
{
    if (busy())
        return false;
    memcpy(g_installed, installed, sizeof(g_installed));
    return start(downloadThread, DATA_DOWNLOADING);
}

void dataFetchCancel(void)
{
    g_cancel = true;
}

void dataFetchStatus(DataStatus *out)
{
    pthread_mutex_lock(&g_lock);
    *out = g_status;
    pthread_mutex_unlock(&g_lock);
    out->done = g_done;
}

void dataFetchTaken(void)
{
    pthread_mutex_lock(&g_lock);
    if (g_status.state == DATA_READY) {
        g_status.state = DATA_CHECKED;
        memset(g_status.ready, 0, sizeof(g_status.ready));
        g_status.serial++;
    }
    pthread_mutex_unlock(&g_lock);
}

void dataFetchExit(void)
{
    g_cancel = true;
    if (g_started) {
        pthread_join(g_thread, NULL);
        g_started = false;
    }
    if (g_network)
        netExit();
    g_network = false;
}
