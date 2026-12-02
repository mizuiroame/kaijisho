// SPDX-License-Identifier: AGPL-3.0-or-later
#include "kd_files.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "kd_text.h"

#define DATE_DIGITS 8
#define PART_ENDING ".part"
#define PATH_SIZE 1024
// SQLite's header.
#define HEADER_SIZE 100
#define HEADER_TITLE "SQLite format 3"
#define AT_PAGE_SIZE 16
#define AT_PAGES 28
#define AT_USER_VERSION 60
#define AT_APPLICATION 68

static const char *const PACKAGES[KD_PACKAGES] = {"core", "examples", "spanish", "names"};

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

bool kdFileUsable(const char *path)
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
    bool usable = kdFileUsable(path);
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

// Whether name ("kd2-core-20261215.db") is a package's file: its package and date.
static bool packageOf(const char *name, KdPackage *package, const char **date)
{
    for (int i = 0; i < KD_PACKAGES; i++) {
        *date = dateOf(name, PACKAGES[i]);
        if (*date) {
            *package = (KdPackage)i;
            return true;
        }
    }
    return false;
}

// A download's leftover: a package's name and ".part".
static bool isPart(const char *name)
{
    char base[KD_FILE_NAME_MAX];
    size_t size = strlen(name), ending = sizeof(PART_ENDING) - 1;
    if (size <= ending || size - ending >= sizeof(base) || strcmp(name + size - ending, PART_ENDING) != 0)
        return false;
    memcpy(base, name, size - ending);
    base[size - ending] = 0;
    KdPackage package;
    const char *date;
    return packageOf(base, &package, &date);
}

static bool pathOf(char *out, size_t size, const char *folder, const char *name, const char *ending)
{
    int n = snprintf(out, size, "%s/%s%s", folder, name, ending);
    return n > 0 && (size_t)n < size;
}

int kdFilesRemoveParts(const char *folder)
{
    int removed = 0;
    char path[PATH_SIZE];
    DIR *dir = opendir(folder);
    if (!dir)
        return 0;
    for (struct dirent *e; (e = readdir(dir)) != NULL;)
        if (isPart(e->d_name) && pathOf(path, sizeof(path), folder, e->d_name, "") && remove(path) == 0)
            removed++;
    closedir(dir);
    return removed;
}

// Removes the files of package dated before date, of any format.
static void removeOlder(const char *folder, KdPackage package, const char *date)
{
    char path[PATH_SIZE];
    DIR *dir = opendir(folder);
    if (!dir)
        return;
    for (struct dirent *e; (e = readdir(dir)) != NULL;) {
        const char *other = dateOf(e->d_name, PACKAGES[package]);
        if (other && strncmp(other, date, DATE_DIGITS) < 0 && pathOf(path, sizeof(path), folder, e->d_name, ""))
            remove(path);
    }
    closedir(dir);
}

bool kdFilesInstall(const char *folder, const char *name)
{
    KdPackage package;
    const char *date;
    char part[PATH_SIZE], path[PATH_SIZE];
    if (!name || strchr(name, '/') || !packageOf(name, &package, &date) || package == KD_PACKAGE_SPANISH ||
        !pathOf(part, sizeof(part), folder, name, PART_ENDING) || !pathOf(path, sizeof(path), folder, name, ""))
        return false;
    struct stat st;
    if (stat(part, &st) != 0)
        return false;
    remove(path);  // The console's card can't rename onto a file.
    if (rename(part, path) != 0)
        return false;
    removeOlder(folder, package, date);
    return true;
}
