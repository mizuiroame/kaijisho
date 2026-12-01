// A small log of what failed, in kaidictionary.log next to the settings: the
// console has no other way to tell why a database couldn't be opened.
#pragma once

// Where the log goes (KaiDictionary's config folder); "" turns it off.
void appLogSetFolder(const char *folder);
// A line, with the time. Short lines only; the file is cut when it grows past 256 KB.
void appLog(const char *format, ...) __attribute__((format(printf, 1, 2)));
