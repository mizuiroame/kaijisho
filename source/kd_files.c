// SPDX-License-Identifier: AGPL-3.0-or-later
#include "kd_files.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "kd_text.h"

#define DATE_DIGITS 8
#define PATH_SIZE 1024
// SQLite's header.
#define HEADER_SIZE 100
#define HEADER_TITLE "SQLite format 3"
#define AT_PAGE_SIZE 16
#define AT_PAGES 28
#define AT_USER_VERSION 60
#define AT_APPLICATION 68

static const char *const PACKAGES[KD_PACKAGES] = {"core", "examples", "spanish"};

// The date in a package's name ("kd", a number or nothing, "-core-", eight digits, ".db"); NULL for other names.
static const char *dateOf(const char *name, const char *package)
{
    if (strncmp(name, "kd", 2) != 0)
        return NULL;
    const char *at = name + 2 + strspn(name + 2, "0123456789");
    size_t size = strlen(package);
    if (at[0] != '-' || strncmp(at + 1, package, size) != 0 || at[1 + size] != '-')
        return NULL;
    at += size + 2;
    return strspn(at, "0123456789") == DATE_DIGITS && strcmp(at + DATE_DIGITS, ".db") == 0 ? at : NULL;
}

static uint32_t number(const unsigned char *bytes)
{
    return (uint32_t)bytes[0] << 24 | (uint32_t)bytes[1] << 16 | (uint32_t)bytes[2] << 8 | bytes[3];
}

// Whether a file has this version's format and all its pages.
static bool isUsable(const char *path)
{
    unsigned char header[HEADER_SIZE];
    struct stat st;
    FILE *f = stat(path, &st) == 0 ? fopen(path, "rb") : NULL;
    if (!f)
        return false;
    bool good = fread(header, 1, sizeof(header), f) == sizeof(header);
    fclose(f);
    if (!good || memcmp(header, HEADER_TITLE, sizeof(HEADER_TITLE)) != 0)
        return false;
    uint64_t page = (uint64_t)header[AT_PAGE_SIZE] << 8 | header[AT_PAGE_SIZE + 1];
    page = page == 1 ? 65536 : page;
    return number(header + AT_APPLICATION) == KD_APPLICATION_ID && number(header + AT_USER_VERSION) == KD_FORMAT &&
           (uint64_t)st.st_size >= page * number(header + AT_PAGES);
}

typedef struct {
    bool usable;
    char date[DATE_DIGITS + 1];
} Best;

// Takes the file as the package's if it's better than what there is.
static void consider(const char *folder, const char *file, const char *date, Best *best, char name[KD_FILE_NAME_MAX])
{
    char path[PATH_SIZE];
    if (strlen(file) >= KD_FILE_NAME_MAX || snprintf(path, sizeof(path), "%s/%s", folder, file) >= (int)sizeof(path))
        return;
    bool usable = isUsable(path);
    int newer = name[0] ? strncmp(date, best->date, DATE_DIGITS) : 1;
    newer = newer ? newer : strcmp(file, name);  // Of the same day: always the same one.
    if (name[0] && (best->usable != usable ? best->usable : newer <= 0))
        return;
    best->usable = usable;
    kdCopy(best->date, sizeof(best->date), date, DATE_DIGITS);
    kdCopy(name, KD_FILE_NAME_MAX, file, strlen(file));
}

bool kdFilesFind(const char *folder, char names[KD_PACKAGES][KD_FILE_NAME_MAX])
{
    Best best[KD_PACKAGES] = {{.usable = false}};
    for (int i = 0; i < KD_PACKAGES; i++)
        names[i][0] = 0;
    DIR *dir = opendir(folder);
    if (!dir)
        return false;
    for (struct dirent *e; (e = readdir(dir)) != NULL;)
        for (int i = 0; i < KD_PACKAGES; i++) {
            const char *date = dateOf(e->d_name, PACKAGES[i]);
            if (date)
                consider(folder, e->d_name, date, &best[i], names[i]);
        }
    closedir(dir);
    return true;
}
