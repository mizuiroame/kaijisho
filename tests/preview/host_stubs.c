// Host stand-in for the console's keyboard: a scripted answer.
#include <stdio.h>
#include <string.h>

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

// The dictionary's download, without a network: preview_data.c sets what it's doing.
#include "datafetch.h"

DataStatus g_preview_data;
int g_preview_data_asked;  // 1: a look, 2: a download, 3: a cancel, 4: a download with the proper names.

void dataFetchInit(const char *folder)
{
    (void)folder;
}

bool dataFetchCheck(void)
{
    g_preview_data_asked = 1;
    return true;
}

bool dataFetchDownload(const char installed[DATA_PACKAGES][DATA_DATE_SIZE])
{
    g_preview_data_asked = strcmp(installed[KD_PACKAGE_NAMES], DATA_GET_NEW) == 0 ? 4 : 2;
    return true;
}

void dataFetchCancel(void)
{
    g_preview_data_asked = 3;
}

void dataFetchStatus(DataStatus *out)
{
    *out = g_preview_data;
}

void dataFetchTaken(void)
{
    g_preview_data.state = DATA_CHECKED;
    g_preview_data.serial++;
}

void dataFetchExit(void)
{
}
