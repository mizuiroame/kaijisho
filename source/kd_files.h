// The databases in a folder, by their names: kd-core-20261201.db.
#pragma once

#include "kd_db.h"

#define KD_FILE_NAME_MAX 64

// The newest file of each package in folder ("" when there's none), by the date in its name.
// False when the folder can't be read.
bool kdFilesFind(const char *folder, char names[KD_PACKAGES][KD_FILE_NAME_MAX]);
