// KaiJisho's screens. They draw the app's state and add their touch targets; they change nothing but
// the height of what they drew.
#pragma once

#include "app.h"
#include "font.h"
#include "gfx.h"
#include "ui_hit.h"

void uiDraw(App *app, uint64_t now_ns);

// ui_list.c
typedef enum { ROW_PLAIN, ROW_LIST, ROW_HISTORY } WordRow;  // Without targets of its own; with a star; and an x.
void uiDrawWordRow(int x, int y, int w, const ListWord *word, bool on, bool favorite, WordRow kind, const char *right,
                   int index);
void uiDrawSearch(App *app, uint64_t now_ns);
// The dictionary isn't open: why, and what to do. button: with "Download the dictionary" and "Look again".
void uiDrawNoData(App *app, bool button);
// Its help line, on the Search tab: A downloads the dictionary, B stops it.
const char *uiNoDataHelp(void);
void uiDrawWords(App *app);  // Favorites and History.
// ui_word.c, ui_kanji.c
void uiDrawWordPage(App *app, uint64_t now_ns);
void uiDrawKanjiPage(App *app, uint64_t now_ns);
void uiDrawKanjiTab(App *app, uint64_t now_ns);
// ui_panels.c
void uiDrawPanel(App *app);

// ui_text.c: text that flows in lines, of words and labels.
typedef struct {
    int x, y;            // Where the next piece goes.
    int left, right;     // Between these.
    int line_h;
    int top, bottom;     // Pieces out of these aren't drawn.
} Flow;

Flow uiFlow(int x, int y, int w, int line_h, int top, int bottom);
void uiFlowNewLine(Flow *f);
// Text broken where it must (at spaces, or anywhere in Japanese).
void uiFlowText(Flow *f, FontFace face, int px, const char *text, Color color);
// A label in a rounded box.
void uiFlowTag(Flow *f, const char *text, Color back, Color front);
// A link: drawn as a key to press, with its target. on: the chosen one.
void uiFlowLink(Flow *f, int px, const char *text, bool on, int link);
// A star, full or only its line.
// "N5", small, with its right end at right: its width, 0 when there's no level.
int uiDrawJlpt(int right, float cy, int level);
// A short text in a box ending at right, as the JLPT level's; its width.
int uiDrawBadge(int right, float cy, const char *text);
void uiDrawStar(float cx, float cy, float radius, bool full, Color color);
void uiDrawPill(int x, int y, int w, int h, const char *key, const char *label, bool on, HitKind kind, int arg);
int uiPillWidth(const char *key, const char *label);
// A page's bar: Back, and its right end's x to draw more at.
void uiDrawPageBar(App *app);
// The bar at a list's right that shows where it is.
void uiDrawScrollBar(int x, int top, int bottom, int scroll, int content);
