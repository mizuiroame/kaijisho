// Host stand-in for the console's keyboard: a scripted answer.
#include <stdio.h>

#include "keyboard_system.h"

const char *g_preview_typed = NULL;  // What the next keyboard "types"; NULL cancels it.

SystemKeyboardResult systemKeyboardInput(const char *title, const char *initial, char *out, size_t size,
                                         size_t max_length)
{
    (void)title;
    (void)initial;
    (void)max_length;
    if (!g_preview_typed)
        return SYSTEM_KEYBOARD_CANCELLED;
    snprintf(out, size, "%s", g_preview_typed);
    g_preview_typed = NULL;
    return SYSTEM_KEYBOARD_OK;
}

// The update check, without a network: preview.c sets what it "found".
#include "updatefetch.h"

UpdateStatus g_preview_update;
bool g_preview_install_asked;

void updateFetchInit(const char *nro_path)
{
    (void)nro_path;
}

bool updateFetchCheck(void)
{
    return false;
}

bool updateFetchInstall(void)
{
    g_preview_install_asked = true;
    return true;
}

void updateFetchStatus(UpdateStatus *out)
{
    *out = g_preview_update;
}

void updateFetchExit(void)
{
}
