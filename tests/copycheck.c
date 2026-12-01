// Checks a test copy with the app's own code: where approot.c puts its folder for the NRO's path, and that the data
// that the app would look for there opens, and answers.
//   copycheck COPY NRO     COPY: what goes in sdmc:/switch; NRO: its path in it
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "approot.h"
#include "kd_files.h"
#include "kd_hand.h"
#include "kd_search.h"
#include "prefs.h"

#define CARD "sdmc:/switch/"
#define CONFIG "/config"

// The card's path as it is in the copy on this PC. False if it isn't in it.
static bool inCopy(const char *copy, const char *path, char *out, size_t size)
{
    if (strncmp(path, CARD, strlen(CARD)) != 0)
        return false;
    int n = snprintf(out, size, "%s/%s", copy, path + strlen(CARD));
    return n > 0 && (size_t)n < size;
}

static int fail(const char *what, const char *path)
{
    printf("COPY: %s: %s\n", what, path);
    return 1;
}

static int checkCore(KdDb *core)
{
    KdHits hits;
    KdSearch *search = kdSearchNew();
    kdSearchJapanese(search, core, "食べさせられた", &hits);
    kdSearchFree(search);
    KdEntry entry;
    if (hits.count < 1 || !kdEntryLoad(core, hits.items[0].entry, &entry))
        return fail("a search finds nothing", "食べさせられた");
    int jlpt = entry.jlpt;
    printf("a search: %s, JLPT N%d\n", kdEntryHead(core, &entry), jlpt);
    kdEntryFree(&entry);
    KdHand *hand = kdHandNew(core, NULL, 0);
    printf("drawings to recognize with: %d\n", hand ? kdHandCount(hand) : 0);
    bool good = hand && kdHandCount(hand) > 6000 && jlpt == 5;
    kdHandFree(hand);
    return good ? 0 : fail("no drawings or no JLPT levels", "the dictionary");
}

int main(int argc, char **argv)
{
    char nro[APPROOT_PATH_MAX], folder[APPROOT_PATH_MAX], local[1024], path[1024 + 192 + 1];
    char names[KD_PACKAGES][KD_FILE_NAME_MAX];
    struct stat st;
    if (argc < 3)
        return 2;
    snprintf(nro, sizeof(nro), CARD "%s", argv[2]);
    if (!inCopy(argv[1], nro, local, sizeof(local)) || stat(local, &st) != 0)
        return fail("no NRO", nro);
    if (!appRootFolder(nro, "kaijisho", folder, sizeof(folder)) || !strstr(folder, CONFIG))
        return fail("no folder of its own", folder);
    folder[strlen(folder) - strlen(CONFIG)] = 0;  // As app.c's setDataFolder.
    snprintf(folder + strlen(folder), sizeof(folder) - strlen(folder), "/data");
    printf("data: %s\n", folder);
    if (!inCopy(argv[1], folder, local, sizeof(local)) || !kdFilesFind(local, names))
        return fail("the data's folder isn't in the copy", folder);
    if (names[KD_PACKAGE_SPANISH][0])
        return fail("the Spanish database must not be there", names[KD_PACKAGE_SPANISH]);
    for (int i = 0; i < KD_PACKAGE_SPANISH; i++) {
        KdDbStatus status;
        snprintf(path, sizeof(path), "%s/%s", local, names[i]);
        KdDb *db = kdDbOpen(path, (KdPackage)i, &status);
        printf("%s: status %d\n", names[i], status);
        if (!db)
            return fail("doesn't open", path);
        int bad = i == KD_PACKAGE_CORE ? checkCore(db) : 0;
        kdDbClose(db);
        if (bad)
            return bad;
    }
    Prefs prefs;
    prefsDefaults(&prefs);
    printf("language: %s\nOK\n", prefs.language);
    return strcmp(prefs.language, "en") == 0 ? 0 : fail("not in English", prefs.language);
}
