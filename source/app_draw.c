// SPDX-License-Identifier: AGPL-3.0-or-later
// Writing a character in the Kanji tab: with a finger on the paper, or with the left stick as a pen and A held.
#include <math.h>
#include <string.h>

#include "app.h"
#include "buttons.h"
#include "kd_text.h"

#define PEN_SPEED 0.42f        // Papers a second, with the stick all the way.
#define PEN_DEAD 0.16f         // The stick's rest.
#define PEN_SPACING 2.0f       // Pixels between two points of a stroke.
#define FRAME_MAX 0.05f        // Seconds: a longer frame counts as this.

static void recognize(App *app)
{
    app->hand_waiting = app->worker && app->ink.count > 0;
    if (app->hand_waiting)
        app->hand_ticket = kdWorkerHand(app->worker, &app->ink);
    else
        appKanjiSetFound(app, NULL, 0, false);
}

void appDrawEnter(App *app, bool drawing)
{
    appKanjiClear(app);
    app->drawing = drawing;
    app->pen_down = false;
    app->pen_x = app->pen_y = (float)PAPER_SIZE / 2.0f;
    app->ink.count = 0;
    appKanjiSetFound(app, NULL, 0, false);
}

void appDrawUndo(App *app)
{
    if (app->pen_down || app->ink.count == 0)
        return;
    app->ink.count--;
    recognize(app);
}

void appDrawClear(App *app)
{
    app->ink.count = 0;
    app->pen_down = false;
    app->pane = PANE_COMPONENTS;
    recognize(app);
}

static void penTo(App *app, bool down, float x, float y)
{
    float most = (float)PAPER_SIZE;
    x = fminf(fmaxf(x, 0), most);
    y = fminf(fmaxf(y, 0), most);
    if (down && !app->pen_down)
        app->pen_down = kdInkBegin(&app->ink, x, y);
    else if (down)
        kdInkAdd(&app->ink, x, y, PEN_SPACING);
    else if (app->pen_down) {
        app->pen_down = false;
        recognize(app);
    }
}

static bool onPaper(const App *app)
{
    return app->drawing && app->view == VIEW_HOME && app->tab == TAB_KANJI && app->panel == PANEL_NONE;
}

bool appDrawTouch(App *app, bool touching, int x, int y)
{
    bool inside = x >= PAPER_X && x < PAPER_X + PAPER_SIZE && y >= PAPER_Y && y < PAPER_Y + PAPER_SIZE;
    bool begins = touching && !app->touch_drawing && !app->touch.down && inside && onPaper(app) && !app->pen_down;
    if (!app->touch_drawing && !begins)
        return false;
    if (begins)
        app->pane = PANE_COMPONENTS;
    bool goes_on = touching && onPaper(app);
    app->touch_drawing = goes_on;
    if (goes_on)
        penTo(app, true, (float)(x - PAPER_X), (float)(y - PAPER_Y));
    else
        penTo(app, false, 0, 0);
    return true;
}

void appDrawPen(App *app, bool held, float stick_x, float stick_y, uint64_t now_ns)
{
    float seconds = app->pen_ns && now_ns > app->pen_ns ? (float)(now_ns - app->pen_ns) / 1e9f : 0;
    app->pen_ns = now_ns;
    if (app->touch_drawing)
        return;
    if (!onPaper(app) || app->pane != PANE_COMPONENTS) {
        if (app->pen_down)  // A panel opened half way: the stroke ends there.
            penTo(app, false, 0, 0);
        app->pen_armed = false;
        return;
    }
    if (!held)
        app->pen_armed = true;  // An A held since before doesn't draw.
    float length = hypotf(stick_x, stick_y);
    if (length > PEN_DEAD) {
        float speed = PEN_SPEED * PAPER_SIZE * fminf(seconds, FRAME_MAX) * fminf(length, 1.0f) / length;
        app->pen_x = fminf(fmaxf(app->pen_x + stick_x * speed, 0), PAPER_SIZE);
        app->pen_y = fminf(fmaxf(app->pen_y + stick_y * speed, 0), PAPER_SIZE);
    }
    penTo(app, held && app->pen_armed, app->pen_x, app->pen_y);
}

void appDrawTake(App *app)
{
    KdHandFound *found = app->worker ? kdWorkerTakeHand(app->worker) : NULL;
    if (found && found->ticket == app->hand_ticket && app->drawing && app->ink.count) {
        app->hand_waiting = false;
        appKanjiSetFound(app, found->found, found->count, false);
    }
    kdHandFoundFree(found);
}

void appDrawOpen(App *app, int index, bool search)
{
    if (index < 0 || index >= app->found_count)
        return;
    uint32_t cp = app->found[index];
    if (!search && !kdIsKana(cp)) {
        appOpenKanji(app, cp);
        return;
    }
    char text[8];  // A kana has no page: the words that begin with it.
    text[kdEncode(cp, text)] = 0;
    appStartSearch(app, text, KD_ASK_JAPANESE);
}

// The buttons of the paper; false for those that the tab's own answer.
bool appDrawButtons(App *app, uint64_t pressed)
{
    if (pressed & HidNpadButton_Minus)
        appDrawEnter(app, !app->drawing);
    else if (!app->drawing)
        return false;
    else if (pressed & HidNpadButton_B)
        appDrawEnter(app, false);
    else if (pressed & HidNpadButton_Y)
        appDrawClear(app);
    else if (pressed & HidNpadButton_L)
        app->pane = PANE_COMPONENTS;
    else if ((pressed & HidNpadButton_R) && app->found_count)
        app->pane = PANE_FOUND;
    else if (app->pane == PANE_FOUND && (pressed & (HidNpadButton_A | HidNpadButton_X)))
        appDrawOpen(app, app->found_list.cursor, pressed & HidNpadButton_X);
    else if (app->pane == PANE_FOUND)
        return false;  // Moving.
    else if (pressed & HidNpadButton_X)
        appDrawUndo(app);
    return true;
}
