// The settings, in config/settings.txt ("key = value" lines).
#pragma once

#include <stdbool.h>

#define PREFS_TEXT_SIZES 3

typedef struct {
    char language[64];       // "en", "es" or a language file's name.
    int accent;              // theme.h.
    bool clock_24h;
    int text_size;           // Of the lists, the pages and the panels: 0 to PREFS_TEXT_SIZES - 1.
    bool start_english;      // A new search looks for meanings, not Japanese.
    bool keep_history;
    bool show_examples;
    bool show_jlpt;
    bool favorites_by_reading;
    bool update_check;       // Asks GitHub at most once a day for a newer KaiJisho.
    long long update_checked;  // When it last did (seconds since 1970), 0 never.
    char update_tag[32];     // The newer version it found then ("v0.4.0"), "" none.
} Prefs;

// The text size as a percentage of the sizes the screens are laid out in (Small: 100).
int prefsTextScale(const Prefs *p);

void prefsDefaults(Prefs *p);
// Values that aren't good are left as they were. False if the file is there and can't be read.
bool prefsLoad(Prefs *p, const char *file);
bool prefsSave(const Prefs *p, const char *file);
