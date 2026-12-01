// SPDX-License-Identifier: AGPL-3.0-or-later
// KaiDictionary SD test: what the dictionary's searches take with the console's microSD. Starting only opens the
// text console and the buttons. When A is pressed it reads the database that is in its folder and, when done,
// adds the numbers to results.txt there. It opens no other file and calls no system service of its own.
#include <stdio.h>
#include <string.h>

#include <switch.h>

#include "bench.h"

#define DATABASE "kd-core-20261201.db"
#define RESULTS "results.txt"
#define FALLBACK_FOLDER "sdmc:/switch/kaidictionary-sd-test"
#define PATH_SIZE 512
#define REPORT_SIZE 8192

static PadState g_pad;
static char g_folder[PATH_SIZE];
static char g_report[REPORT_SIZE];  // Kept in memory until the measures end: writing would disturb them.
static size_t g_used;
static bool g_exit;

// Where the .nro is, from how it was started.
static void findFolder(const char *nro)
{
    const char *slash = nro ? strrchr(nro, '/') : NULL;
    size_t size = slash ? (size_t)(slash - nro) : 0;
    if (!nro || strncmp(nro, "sdmc:/", 6) != 0 || size <= 6 || size >= sizeof(g_folder)) {
        snprintf(g_folder, sizeof(g_folder), "%s", FALLBACK_FOLDER);
        return;
    }
    memcpy(g_folder, nro, size);
    g_folder[size] = 0;
}

static void showLine(const char *text)
{
    printf("%s\n", text);
    consoleUpdate(NULL);
    int n = snprintf(g_report + g_used, sizeof(g_report) - g_used, "%s\n", text);
    if (n > 0 && (size_t)n < sizeof(g_report) - g_used)
        g_used += (size_t)n;
}

static bool wantsStop(void)
{
    padUpdate(&g_pad);
    u64 down = padGetButtonsDown(&g_pad);
    if ((down & HidNpadButton_Plus) || !appletMainLoop())
        g_exit = true;
    return g_exit || (down & HidNpadButton_B);
}

static double nowMs(void)
{
    return (double)armTicksToNs(armGetSystemTick()) / 1e6;
}

static bool saveReport(void)
{
    char path[PATH_SIZE + sizeof(RESULTS) + 1];
    snprintf(path, sizeof(path), "%s/%s", g_folder, RESULTS);
    FILE *f = fopen(path, "a");
    if (!f)
        return false;
    bool good = fwrite(g_report, 1, g_used, f) == g_used && fputs("\n", f) >= 0;
    return fclose(f) == 0 && good;
}

static void measure(void)
{
    static const BenchHost HOST = {showLine, wantsStop, nowMs};
    char path[PATH_SIZE + sizeof(DATABASE) + 1];
    snprintf(path, sizeof(path), "%s/%s", g_folder, DATABASE);
    g_used = 0;
    consoleClear();
    printf("Measuring. B stops it.\n\n");
    consoleUpdate(NULL);
    benchRun(path, &HOST);
    printf(saveReport() ? "\nSaved in results.txt\n" : "\nCouldn't write results.txt\n");
    printf("A: measure again   +: exit\n");
    consoleUpdate(NULL);
}

int main(int argc, char **argv)
{
    findFolder(argc > 0 ? argv[0] : NULL);
    consoleInit(NULL);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&g_pad);
    printf("KaiDictionary SD test\n\nIt reads %s/%s\nand writes the numbers to %s there. Nothing else.\n\n", g_folder,
           DATABASE, RESULTS);
    printf("A: measure (about a minute)   +: exit\n");
    while (!g_exit && appletMainLoop()) {
        padUpdate(&g_pad);
        u64 down = padGetButtonsDown(&g_pad);
        if (down & HidNpadButton_Plus)
            break;
        if (down & HidNpadButton_A)
            measure();
        consoleUpdate(NULL);
    }
    consoleExit(NULL);
    return 0;
}
