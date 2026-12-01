// The settings, in config/settings.txt ("key = value" lines).
#pragma once

#include <stdbool.h>

#define PREFS_TEXT_SIZES 3

typedef struct {
    char language[64];       // "en", "es" or a language file's name.
    int accent;              // theme.h.
    bool clock_24h;
    int text_size;           // Of a word's page: 0 to PREFS_TEXT_SIZES - 1.
    bool start_english;      // A new search looks for meanings, not Japanese.
    bool keep_history;
    bool show_examples;
    bool show_jlpt;
    bool show_spanish;       // With the Spanish package.
    bool favorites_by_reading;
} Prefs;

void prefsDefaults(Prefs *p);
// Values that aren't good are left as they were. False if the file is there and can't be read.
bool prefsLoad(Prefs *p, const char *file);
bool prefsSave(const Prefs *p, const char *file);
