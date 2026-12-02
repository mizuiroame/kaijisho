// Proper names (the optional JMnedict package, in data/out as build_db.py makes it): shown after a search's words
// with a badge, their kinds in the app's language; A or a tap says what one is, X can't make it a favorite.
#include <string.h>

#include "buttons.h"
#include "preview.h"

// The first name's row of the search, -1 if none.
static int firstName(const App *app)
{
    for (int i = 0; app->results && i < app->results->count; i++)
        if (app->results->rows[i].hit.match == KD_MATCH_NAME)
            return i;
    return -1;
}

void namesScreens(App *app)
{
    if (!appHasNames(app)) {
        problem("no proper names", "data/out has no kd2-names-*.db: tools/build_db.py names");
        return;
    }
    type(app, "tanaka");
    int row = firstName(app);
    expect(app->ask == KD_ASK_JAPANESE && row >= 0, "romaji finds proper names");
    expect(row < 0 || row == 0 || app->results->rows[row - 1].hit.match != KD_MATCH_NAME, "after the words");
    app->search_list.cursor = row < 0 ? 0 : row;
    app->search_list.scroll = 0;
    shot(app, "07-names");
    int favorites = app->favorites.count;
    press(app, HidNpadButton_X);
    expect(app->favorites.count == favorites, "X can't make a name a favorite");
    press(app, HidNpadButton_A);
    expect(app->view == VIEW_HOME && app->notices.count == 1, "A says what a name is");
    for (int i = 0; i < 30; i++)
        turn(app);  // The notice in place.
    shotKeep(app, "07-name-said");
    app->notices = (Notices){0};
    expect(tap(app, HIT_ROW_WORD, row) && app->view == VIEW_HOME && app->notices.count == 1, "so does a tap");
    app->notices = (Notices){0};
    type(app, "田中");
    expect(firstName(app) > 0, "Japanese: the words, then the names");
    type(app, "street");
    expect(app->ask == KD_ASK_ENGLISH && firstName(app) < 0, "a meaning never finds names");
}
