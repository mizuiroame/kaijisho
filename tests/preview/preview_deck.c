// The favorites as a deck for KaiCards and Anki: the + menu's row, by touch and by buttons, the file the worker
// writes and its notice; and the favorites' menu, the longest, at the largest text size.
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "buttons.h"
#include "preview.h"

static int deckRow(const App *app)
{
    MenuItem items[MENU_COUNT];
    int rows = appMenuRows(app, items);
    for (int i = 0; i < rows; i++)
        if (items[i] == MENU_EXPORT_DECK)
            return i;
    return -1;
}

static void waitDeck(App *app)
{
    for (int i = 0; i < 3000 && app->deck_ticket; i++)
        turn(app);
    expect(!app->deck_ticket && access(app->deck_path, F_OK) == 0, "the deck is written");
}

// With the favorites' + menu open; it's left open.
void deckScreens(App *app)
{
    char old[64] = "home/kaijisho/kaijisho-favorites.apkg";
    for (int i = 2; i <= 10; i++) {  // Of an earlier run.
        unlink(old);
        snprintf(old, sizeof(old), "home/kaijisho/kaijisho-favorites-%d.apkg", i);
    }
    int row = deckRow(app);
    expect(row >= 0, "the favorites' menu has the deck");
    expect(tap(app, HIT_MENU_ITEM, row) && app->deck_ticket, "a tap writes the deck");
    waitDeck(app);
    expect(app->deck_count == app->favorites.count && strstr(app->deck_path, "kaijisho-favorites.apkg"),
           "all the favorites, in a free name");
    shotKeep(app, "31-favorites-deck");
    char first[sizeof(app->deck_path)];
    memcpy(first, app->deck_path, sizeof(first));
    app->notices = (Notices){0};
    press(app, HidNpadButton_Plus);
    for (int i = 0; i < row; i++)
        press(app, HidNpadButton_Down);
    press(app, HidNpadButton_A);
    waitDeck(app);
    expect(strstr(app->deck_path, "kaijisho-favorites-2.apkg") != NULL, "A writes another, never over the first");
    unlink(first);  // The next language's start from none again.
    unlink(app->deck_path);
    app->notices = (Notices){0};
    int size = app->prefs.text_size;
    app->prefs.text_size = PREFS_TEXT_SIZES - 1;
    press(app, HidNpadButton_Plus);
    shot(app, "31-favorites-menu-large");
    press(app, HidNpadButton_B);
    app->prefs.text_size = size;
    press(app, HidNpadButton_Plus);
}
