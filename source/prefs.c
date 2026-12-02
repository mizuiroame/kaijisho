// SPDX-License-Identifier: AGPL-3.0-or-later
#include "prefs.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "theme.h"

#define LINE_SIZE 256
#define PATH_SIZE 600
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

int prefsTextScale(const Prefs *p)
{
    static const int SCALES[PREFS_TEXT_SIZES] = {100, 120, 140};
    return p->text_size >= 0 && p->text_size < PREFS_TEXT_SIZES ? SCALES[p->text_size] : SCALES[1];
}

void prefsDefaults(Prefs *p)
{
    memset(p, 0, sizeof(*p));
    snprintf(p->language, sizeof(p->language), "en");
    p->clock_24h = true;
    p->text_size = 1;
    p->keep_history = p->show_examples = p->show_jlpt = p->update_check = true;
}

static char *trim(char *s)
{
    s += strspn(s, " \t");
    size_t n = strlen(s);
    while (n > 0 && strchr(" \t\r\n", s[n - 1]))
        s[--n] = 0;
    return s;
}

static bool number(const char *text, int max, int *out)
{
    char *end;
    long v = strtol(text, &end, 10);
    if (end == text || *end || v < 0 || v > max)
        return false;
    *out = (int)v;
    return true;
}

static void setValue(Prefs *p, const char *key, const char *value)
{
    const struct {
        const char *key;
        bool *value;
    } flags[] = {
        {"clock_24h", &p->clock_24h},         {"start_english", &p->start_english},
        {"keep_history", &p->keep_history},   {"show_examples", &p->show_examples},
        {"show_jlpt", &p->show_jlpt},         {"favorites_by_reading", &p->favorites_by_reading},
        {"update_check", &p->update_check},
    };
    int v;
    for (size_t i = 0; i < COUNT(flags); i++)
        if (strcmp(key, flags[i].key) == 0 && number(value, 1, &v))
            *flags[i].value = v == 1;
    if (strcmp(key, "accent") == 0 && number(value, THEME_ACCENT_COUNT - 1, &v))
        p->accent = v;
    if (strcmp(key, "text_size") == 0 && number(value, PREFS_TEXT_SIZES - 1, &v))
        p->text_size = v;
    if (strcmp(key, "update_checked") == 0)
        p->update_checked = strtoll(value, NULL, 10);
    if (strcmp(key, "update_tag") == 0 && strlen(value) < sizeof(p->update_tag) && !strpbrk(value, "/\\"))
        snprintf(p->update_tag, sizeof(p->update_tag), "%s", value);
    if (strcmp(key, "language") == 0 && strlen(value) < sizeof(p->language) && !strpbrk(value, "/\\"))
        snprintf(p->language, sizeof(p->language), "%s", value);
}

bool prefsLoad(Prefs *p, const char *file)
{
    FILE *f = fopen(file, "r");
    if (!f)
        return errno == ENOENT;
    char line[LINE_SIZE];
    while (fgets(line, sizeof(line), f)) {
        char *equals = strchr(line, '=');
        if (line[0] == '#' || !equals)
            continue;
        *equals = 0;
        setValue(p, trim(line), trim(equals + 1));
    }
    bool good = !ferror(f);
    fclose(f);
    return good;
}

bool prefsSave(const Prefs *p, const char *file)
{
    char temporary[PATH_SIZE];
    if (snprintf(temporary, sizeof(temporary), "%s.new", file) >= (int)sizeof(temporary))
        return false;
    FILE *f = fopen(temporary, "w");
    if (!f)
        return false;
    fprintf(f, "# KaiJisho's settings\n");
    fprintf(f, "language = %s\naccent = %d\nclock_24h = %d\ntext_size = %d\n", p->language, p->accent, p->clock_24h,
            p->text_size);
    fprintf(f, "start_english = %d\nkeep_history = %d\nshow_examples = %d\n", p->start_english, p->keep_history,
            p->show_examples);
    fprintf(f, "favorites_by_reading = %d\nshow_jlpt = %d\n", p->favorites_by_reading, p->show_jlpt);
    fprintf(f, "update_check = %d\nupdate_checked = %lld\nupdate_tag = %s\n", p->update_check, p->update_checked,
            p->update_tag);
    bool good = !ferror(f);
    good = fclose(f) == 0 && good;
    if (!good)
        return false;
    remove(file);
    return rename(temporary, file) == 0;
}
