// What preview.c shares with the other screens' files (preview_data.c).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "app.h"
#include "ui_hit.h"

extern const char *g_prefix;
extern uint64_t g_now;

void problem(const char *what, const char *where);
void expect(bool good, const char *what);
void draw(App *app);
// Draws app, checks its texts and targets, and writes the picture; shot without the notices, shotKeep with them.
void shot(App *app, const char *name);
void shotKeep(App *app, const char *name);
void turn(App *app);
void settle(App *app);
void press(App *app, uint64_t buttons);
bool tap(App *app, HitKind kind, int arg);
void type(App *app, const char *text);

// preview_data.c: downloading the dictionary.
void dataScreens(App *app);
void noDataScreens(const char *language);
// preview_deck.c: the favorites as a deck (.apkg).
void deckScreens(App *app);
// preview_names.c: proper names in a search.
void namesScreens(App *app);
