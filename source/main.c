// SPDX-License-Identifier: AGPL-3.0-or-later
// KaiJisho: an offline Japanese dictionary for Switch 2 homebrew (kaiHEN + libounce).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <switch.h>

#include "app.h"
#include "update.h"
#include "approot.h"
#include "buttons.h"
#include "font.h"
#include "gfx.h"
#include "input.h"
#include "sysinfo.h"
#include "ui.h"

#define SCREEN_W 1280
#define SCREEN_H 720
#define PANEL_W 1920  // In case the touch panel reports its own resolution.

static char g_folder[APPROOT_PATH_MAX];

static uint64_t nowNs(void)
{
    return armTicksToNs(armGetSystemTick());
}

static void readTouch(App *app, uint64_t now)
{
    static bool full_hd;  // Seen coordinates beyond 1280x720: scale them down.
    HidTouchScreenState state = {0};
    bool touching = hidGetTouchScreenStates(&state, 1) > 0 && state.count > 0;
    int x = touching ? (int)state.touches[0].x : 0, y = touching ? (int)state.touches[0].y : 0;
    if (x >= SCREEN_W || y >= SCREEN_H)
        full_hd = true;
    if (full_hd) {
        x = x * SCREEN_W / PANEL_W;
        y = y * SCREEN_W / PANEL_W;
    }
    appHandleTouch(app, touching, x, y, now);
}

static void runLoop(App *app)
{
    PadState pad;
    padInitializeDefault(&pad);
    hidInitializeTouchScreen();
    InputRepeat repeat;
    inputRepeatInit(&repeat, BUTTONS_REPEATING | HidNpadButton_Left | HidNpadButton_Right);
    while (!app->quit && appletMainLoop()) {
        padUpdate(&pad);
        uint64_t now = nowNs();
        uint64_t pressed = inputRepeatUpdate(&repeat, padGetButtonsDown(&pad), padGetButtons(&pad), now);
        appHandleButtons(app, pressed, now);
        HidAnalogStickState stick = padGetStickPos(&pad, 0);
        appDrawPen(app, padGetButtons(&pad) & HidNpadButton_A, (float)stick.x / JOYSTICK_MAX, -(float)stick.y / JOYSTICK_MAX, now);
        readTouch(app, now);
        appUpdate(app, now);
        sysinfoGet(&app->sys, now);
        gfxBegin();
        uiDraw(app, now);
        gfxEnd();
    }
}

// Shows why KaiJisho can't start on libnx's text console until + is pressed,
// and writes it to error.txt in the app's folder.
static void startupError(const char *message)
{
    char path[APPROOT_PATH_MAX + 16];
    snprintf(path, sizeof(path), "%s/error.txt", g_folder);
    FILE *f = fopen(path, "w");
    if (f) {
        fprintf(f, "%s\n", message);
        fclose(f);
    }
    consoleInit(NULL);
    printf("\n  %s\n\n  Press + to exit.\n", message);
    PadState pad;
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus)
            break;
        consoleUpdate(NULL);
    }
    consoleExit(NULL);
}

#ifdef KAIJISHO_DATA_TEST
// A test build asks a server on the PC for the "release" instead of GitHub: its address ("http://192.168.0.10:8099")
// is in test-server.txt in the config folder. Never in a normal build.
static void useTestServer(void)
{
    char path[APPROOT_PATH_MAX + 32], base[128] = "";
    snprintf(path, sizeof(path), "%s/test-server.txt", g_folder);
    FILE *f = fopen(path, "r");
    if (f && fgets(base, sizeof(base), f) && strncmp(base, "http://", 7) == 0)
        updateSetSite(base);
    if (f)
        fclose(f);
}
#endif

int main(int argc, char **argv)
{
    appRootFolder(argc > 0 ? argv[0] : NULL, "kaijisho", g_folder, sizeof(g_folder));
    appRootMakeFolder(g_folder);
    srand((unsigned)time(NULL));
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);

    if (!gfxInit()) {
        startupError("KaiJisho could not start drawing (the GPU or its window).");
        return 1;
    }
    if (!fontInit()) {
        gfxExit();
        startupError("KaiJisho could not load its fonts.");
        return 1;
    }
    sysinfoInit();
#ifdef KAIJISHO_DATA_TEST
    useTestServer();
#endif
    static App app;
    appInit(&app, g_folder);
    appStartUpdates(&app, argc > 0 ? argv[0] : NULL);  // The network starts only if a check is due (netInit).
    runLoop(&app);

    appStopUpdates();  // Its download cancelled, its thread joined.
    appDataStop();     // The dictionary's too: its .part removed.
    appFree(&app);
    sysinfoExit();
    fontExit();
    gfxExit();
    return 0;
}
