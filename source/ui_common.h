// Colors, layout and small drawings shared by KaiJisho's screens.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "font.h"
#include "gfx.h"
#include "sysinfo.h"
#include "theme.h"

// Ink on dark paper, with the red of a seal (themeApply's first).
#define COLOR_BG GFX_RGB(0x15, 0x13, 0x12)
#define COLOR_SURFACE GFX_RGB(0x20, 0x1D, 0x1B)
#define COLOR_SURFACE_HI GFX_RGB(0x34, 0x2F, 0x2C)
#define COLOR_ACCENT g_accent  // Chosen in Settings (theme.h).
#define COLOR_TEXT GFX_RGB(0xF4, 0xEF, 0xE8)
#define COLOR_DIM GFX_RGB(0xB3, 0xA9, 0xA0)
#define COLOR_FAINT GFX_RGB(0x6E, 0x66, 0x60)
#define COLOR_ERROR GFX_RGB(0xF2, 0xB5, 0x4A)
#define COLOR_CHARGING GFX_RGB(0x5B, 0xD6, 0x7A)
#define COLOR_COMMON GFX_RGB(0x7F, 0xC9, 0x8F)    // A common word.
#define COLOR_PAPER GFX_RGB(0xEF, 0xE6, 0xD6)     // The manuscript paper kanji are drawn on,
#define COLOR_PAPER_LINE GFX_RGB(0xD2, 0xA8, 0x93)  // its lines,
#define COLOR_INK GFX_RGB(0x2A, 0x22, 0x1E)       // and the ink.

#define MARGIN 32
#define HEADER_H 64

// The text size chosen in Settings (prefsTextScale), set by uiDraw for each frame. uiPx scales a size or a length
// of the lists and the pages; uiPanelPx those of the menus and Settings, up to 120 %, so that the longest still fit.
void uiSetTextScale(int percent);
int uiPx(int px);
int uiPanelPx(int px);

// The clock and the battery, right-aligned to right at y (the header's line).
// Where they begin, at the left.
int uiDrawStatus(const SysInfo *sys, bool clock_24h, int right, int y, Color text, Color dim);

// The X (quits) and the title (opens the menu) at the top left. Where the title ends.
int uiDrawHeader(const char *title);
// Splits text into up to max_lines lines of width w (words kept whole when they can be): how many.
// Counts texts that didn't fit where they're drawn (a help line's items, wrapped lines past the last): the preview
// fails on any. uiTextsCut gives how many since it was last called.
void uiNoteCut(void);
int uiTextsCut(void);
int uiWrapLines(FontFace face, int px, const char *text, int w, char lines[][160], int max_lines);
// A spinner: dots around (cx, cy) going round.
void uiDrawSpinner(float cx, float cy, float r, uint64_t now_ns, Color color);
// A panel's row, as the other Kai apps': chosen, a lighter band with the accent's mark at its left.
void uiRowHighlight(int x, int y, int w, int h);
// The help line at the bottom.
void uiDrawFooter(const char *help);
// Darkens what's under a panel, and makes a tap there close it.
void uiDim(void);
// The Back pill of a page of the panel at (x, y); returns the width its title leaves to it.
int uiDrawPanelBack(int x, int y);
