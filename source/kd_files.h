// The databases in a folder, by their names: kd2-core-20261201.db, of format 2. (The first format's had no number.)
#pragma once

#include "kd_db.h"

#define KD_FILE_NAME_MAX 64

// The best file of each package in folder ("" when there's none): the newest, by the date in its name, of those that
// this version can use (the format in the file itself, and the file whole); without any, the newest of the others, to
// say what's wrong with it. False when the folder can't be read. Nothing is changed there.
bool kdFilesFind(const char *folder, char names[KD_PACKAGES][KD_FILE_NAME_MAX]);
