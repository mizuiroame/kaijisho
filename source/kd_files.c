// SPDX-License-Identifier: AGPL-3.0-or-later
#include "kd_files.h"

#include <dirent.h>
#include <string.h>

#include "kd_text.h"

#define DATE_DIGITS 8

static const char *const PREFIXES[KD_PACKAGES] = {"kd-core-", "kd-examples-", "kd-spanish-"};

// Whether name is prefix, eight digits and ".db".
static bool isPackage(const char *name, const char *prefix)
{
    size_t size = strlen(prefix);
    return strncmp(name, prefix, size) == 0 && strspn(name + size, "0123456789") == DATE_DIGITS &&
           strcmp(name + size + DATE_DIGITS, ".db") == 0;
}

bool kdFilesFind(const char *folder, char names[KD_PACKAGES][KD_FILE_NAME_MAX])
{
    for (int i = 0; i < KD_PACKAGES; i++)
        names[i][0] = 0;
    DIR *dir = opendir(folder);
    if (!dir)
        return false;
    for (struct dirent *e; (e = readdir(dir)) != NULL;)
        for (int i = 0; i < KD_PACKAGES; i++)
            if (isPackage(e->d_name, PREFIXES[i]) && strcmp(e->d_name, names[i]) > 0)
                kdCopy(names[i], KD_FILE_NAME_MAX, e->d_name, strlen(e->d_name));
    closedir(dir);
    return true;
}
