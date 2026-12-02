// The databases in a folder, by their names: kd2-core-20261201.db, of format 2. (The first format's had no number.)
#pragma once

#include "kd_db.h"

#define KD_FILE_NAME_MAX 64

// The best file of each package in folder ("" when there's none): the newest, by the date in its name, of those that
// this version can use (the format in the file itself, and the file whole); without any, the newest of the others, to
// say what's wrong with it. False when the folder can't be read. Nothing is changed there.
bool kdFilesFind(const char *folder, char names[KD_PACKAGES][KD_FILE_NAME_MAX]);

// Whether the file at path has this version's format and all its pages (what kdFilesFind asks of a file).
bool kdFileUsable(const char *path);
// Removes what downloads left in folder: kd*-*.db.part files, nothing else. How many were removed.
int kdFilesRemoveParts(const char *folder);
// Puts a downloaded database in place: <folder>/<name>.part becomes <name> ("kd2-core-20261215.db"; one there by
// that name is replaced), and the files of the same package with an older date (kd*-core-*.db) are removed, of any
// format. Nothing else in the folder is touched. No database of the folder may be open. False if it couldn't be done
// (the files that were there are kept).
bool kdFilesInstall(const char *folder, const char *name);
