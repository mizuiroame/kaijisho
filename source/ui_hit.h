// Touch targets. The UI adds a region for each control as it draws it; a
// tap is matched against the regions of the last frame, topmost first, so
// touch areas always match what is on screen.
#pragma once

#include <stdbool.h>

#define HIT_MAX_REGIONS 512

typedef enum {
    HIT_EXIT,          // The X in the corner: asks to quit.
    HIT_MENU_BUTTON,   // The title: opens the + menu.
    HIT_TAB,           // arg: a home tab.
    HIT_LIST,          // A list's whole area, for drags.
    HIT_ROW_WORD,      // arg: a row of the list on screen (a tab's, or a kanji's words).
    HIT_SEARCH,        // The search box.
    HIT_ASK,           // arg: the way of searching (KdAsk).
    HIT_BACK,          // A page's back arrow.
    HIT_FAVORITE,      // A page's star.
    HIT_STEP,          // arg: -1 or 1: the word before or after.
    HIT_LINK,          // arg: a link of a word's page.
    HIT_STROKES,       // A kanji's drawing: draws it again.
    HIT_COMPONENT,     // arg: a component.
    HIT_FOUND,         // arg: a kanji found.
    HIT_KANJI_TYPE,    // Kanji by reading.
    HIT_KANJI_CLEAR,
    HIT_GRID,          // arg: a pane's whole area, for drags.
    HIT_DRAW,          // Writing kanji, or choosing components again.
    HIT_DRAW_UNDO,     // The last stroke.
    HIT_DRAW_CLEAR,
    HIT_RETRY,         // Look for the data again.
    HIT_ROW_STAR,      // arg: a row: in or out of the favorites.
    HIT_ROW_REMOVE,    // arg: a row of the history.
    HIT_MENU_ITEM,     // arg: a row of the + menu (-1: the panel itself).
    HIT_EXIT_ITEM,     // arg: 0 Exit, 1 Cancel.
    HIT_CONFIRM_ITEM,  // arg: 0 the action, 1 Cancel.
    HIT_OVERLAY_OUT,   // Outside a panel: closes it.
    HIT_NOTICE,        // A notice bubble: a tap sends it away.
    HIT_ROW,           // arg: a row of a panel in pages (-1: the panel itself).
    HIT_ROW_STEP,      // arg: row * 2, + 1 for the right half: steps a value back or forward.
    HIT_PANEL_BACK,    // A panel page's Back.
    HIT_PICK,          // arg: a row of a list to choose from (-1: the panel itself).
    HIT_DATA_DOWNLOAD, // Without the dictionary: downloads it.
    HIT_DATA_CANCEL,   // Stops its download.
} HitKind;

typedef struct {
    int x, y, w, h;
    HitKind kind;
    int arg;
} HitRegion;

void uiHitReset(void);
void uiHitAdd(int x, int y, int w, int h, HitKind kind, int arg);
// Targets added from now on are cut to between top and bottom (a list's place).
void uiHitClip(int top, int bottom);
// The topmost region at (x, y), or NULL.
const HitRegion *uiHitFind(int x, int y);
// The regions of the last frame, bottom first: for checks.
int uiHitCount(void);
const HitRegion *uiHitAt(int index);
