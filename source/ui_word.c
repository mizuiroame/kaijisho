// SPDX-License-Identifier: AGPL-3.0-or-later
// A word's page: how it's written at the left, what it means at the right.
#include <stdio.h>
#include <string.h>

#include "lang.h"
#include "tagnames.h"
#include "ui.h"
#include "ui_buttons.h"
#include "ui_common.h"
#include "ui_hit.h"

#define LEFT_W 400
#define RIGHT_X (MARGIN + LEFT_W + 36)
#define PAD 18
#define HEAD_PX_MAX 72
#define HEAD_PX_MIN 30
#define FORMS_SHOWN 8

typedef struct {
    App *app;
    const KdDb *core;
    const KdEntry *entry;
    Flow flow;
    int px;        // The meanings' size.
    int link;      // The next link's number.
    int chosen;    // The link that A opens.
} Page;

static int bodyPx(const App *app)
{
    static const int SIZES[PREFS_TEXT_SIZES] = {19, 22, 27};
    return SIZES[app->prefs.text_size];
}

// The biggest size that fits the width.
static int fittingPx(const char *text, int w)
{
    int px = HEAD_PX_MAX;
    while (px > HEAD_PX_MIN && fontTextWidth(FONT_BOLD, px, text) > w)
        px -= 2;
    return px;
}

static void flowTags(Page *p, KdNumbers tags, Color back, Color front)
{
    for (int i = 0; i < tags.count; i++) {
        const KdTag *tag = p->core ? kdDbTag(p->core, tags.items[i]) : NULL;
        if (tag)
            uiFlowTag(&p->flow, tagName(tag->code, tag->name), back, front);
    }
}

static bool isSearchOnly(const Page *p, const KdWordForm *form)
{
    for (int i = 0; i < form->info.count; i++) {
        const KdTag *tag = p->core ? kdDbTag(p->core, form->info.items[i]) : NULL;
        if (tag && (strcmp(tag->code, "sK") == 0 || strcmp(tag->code, "sk") == 0))
            return true;
    }
    return false;
}

static bool isCommon(const KdEntry *e)
{
    for (int i = 0; i < e->kanji_count; i++)
        if (e->kanji[i].common)
            return true;
    for (int i = 0; i < e->kana_count; i++)
        if (e->kana[i].common)
            return true;
    return false;
}

// The forms after the first one shown, each with its marks.
static void drawForms(Page *p, const KdWordForm *forms, int count, const char *shown)
{
    int drawn = 0;
    for (int i = 0; i < count && drawn < FORMS_SHOWN; i++) {
        if (isSearchOnly(p, &forms[i]) || (shown && strcmp(forms[i].text, shown) == 0))
            continue;
        uiFlowText(&p->flow, FONT_REGULAR, 23, forms[i].text, COLOR_TEXT);
        p->flow.x += 12;
        flowTags(p, forms[i].info, COLOR_SURFACE_HI, COLOR_DIM);
        uiFlowNewLine(&p->flow);
        drawn++;
    }
}

static void drawKanjiLinks(Page *p)
{
    const App *app = p->app;
    if (app->link_count == 0 || app->links[0].kind != LINK_KANJI)
        return;
    fontDraw(FONT_REGULAR, 16, p->flow.left, p->flow.y, T("Kanji"), COLOR_FAINT);
    p->flow.y += 26;
    p->flow.line_h = 56;
    for (; p->link < app->link_count && app->links[p->link].kind == LINK_KANJI; p->link++)
        uiFlowLink(&p->flow, 34, app->links[p->link].text, p->link == p->chosen, p->link);
}

static void drawLeft(Page *p)
{
    const KdEntry *e = p->entry;
    const char *head = kdEntryHead(p->core, e), *reading = kdEntryReading(p->core, e);
    bool kana = !head || kdEntryUsuallyKana(p->core, e);
    const char *big = kana ? reading : head, *small = kana ? (head ? head : "") : reading;
    int w = LEFT_W - 2 * PAD, x = MARGIN + PAD;
    gfxFillRoundRect(MARGIN, PAGE_TOP, LEFT_W, appListBottom() - PAGE_TOP - 8, 18, COLOR_SURFACE);
    gfxFillRect(MARGIN, PAGE_TOP + 26, 4, 124, COLOR_ACCENT);
    fontDrawClipped(FONT_REGULAR, 24, x, PAGE_TOP + 20, w, small, COLOR_ACCENT);
    gfxSetClip(x, PAGE_TOP + 50, w, 108);
    fontDrawMiddle(FONT_BOLD, fittingPx(big, w), x, (float)PAGE_TOP + 104.0f, big, COLOR_TEXT);
    gfxResetClip();
    p->flow = uiFlow(x, PAGE_TOP + 166, w, 34, PAGE_TOP, appListBottom() - 8);
    if (isCommon(e))
        uiFlowTag(&p->flow, T("common"), COLOR_COMMON, COLOR_BG);
    if (e->jlpt && p->app->prefs.show_jlpt) {
        char level[64];
        snprintf(level, sizeof(level), T("JLPT N%d (estimate)"), e->jlpt);
        uiFlowTag(&p->flow, level, COLOR_SURFACE_HI, COLOR_COMMON);
    }
    if (p->flow.x > p->flow.left)
        uiFlowNewLine(&p->flow);
    drawForms(p, e->kanji, e->kanji_count, head);
    drawForms(p, e->kana, e->kana_count, reading);
    p->flow.y += 10;
    drawKanjiLinks(p);
}

// "丸・まる・1" as a link to 丸; its number is the next one.
static void drawSee(Page *p, const char *label, const KdTexts *see)
{
    if (see->count == 0)
        return;
    uiFlowNewLine(&p->flow);
    uiFlowText(&p->flow, FONT_REGULAR, p->px - 4, label, COLOR_FAINT);
    p->flow.x += 10;
    for (int i = 0; i < see->count && p->link < p->app->link_count; i++, p->link++)
        uiFlowLink(&p->flow, p->px - 3, p->app->links[p->link].text, p->link == p->chosen, p->link);
}

static void drawLoans(Page *p, const KdSense *s)
{
    for (int i = 0; i < s->loan_count; i++) {
        char text[200];
        snprintf(text, sizeof(text), s->loans[i].wasei ? "%s: %s (wasei)" : "%s: %s", s->loans[i].language,
                 s->loans[i].text);
        uiFlowNewLine(&p->flow);
        uiFlowText(&p->flow, FONT_REGULAR, p->px - 4, text, COLOR_FAINT);
    }
}

static void drawGlosses(Page *p, const KdSense *s)
{
    static const char *const KINDS[] = {"", N_("literally"), N_("figuratively"), N_("explanation"), N_("trademark")};
    for (int g = 0; g < s->gloss_count; g++) {
        if (g > 0)
            uiFlowText(&p->flow, FONT_REGULAR, p->px, "; ", COLOR_FAINT);
        if (s->glosses[g].kind != KD_GLOSS_PLAIN) {
            uiFlowText(&p->flow, FONT_REGULAR, p->px - 4, T(KINDS[s->glosses[g].kind]), COLOR_FAINT);
            uiFlowText(&p->flow, FONT_REGULAR, p->px, " ", COLOR_FAINT);
        }
        uiFlowText(&p->flow, FONT_REGULAR, p->px, s->glosses[g].text, COLOR_TEXT);
    }
}

// "only for かな": the forms a sense is limited to.
static void drawLimits(Page *p, KdNumbers only, const KdWordForm *forms)
{
    for (int i = 0; i < only.count; i++) {
        char text[200];
        snprintf(text, sizeof(text), T("only %s"), forms[only.items[i]].text);
        uiFlowTag(&p->flow, text, COLOR_SURFACE, COLOR_DIM);
    }
}

static void drawSentence(Page *p, const KdSentence *s, int px, Color color)
{
    if (!s->text[0])
        return;
    uiFlowText(&p->flow, FONT_REGULAR, px, s->text, color);
    uiFlowNewLine(&p->flow);
}

// CC BY: who wrote each sentence, and its number on Tatoeba.
static void drawAuthors(Page *p, const KdExample *x)
{
    const KdSentence *all[] = {&x->japanese, &x->english, &x->spanish};
    char text[400] = "Tatoeba ";
    for (size_t i = 0; i < 3; i++)
        if (all[i]->text[0] && strlen(text) < 280)
            snprintf(text + strlen(text), sizeof(text) - strlen(text), "%s#%d %s", i ? ", " : "", all[i]->id,
                     all[i]->author);
    uiFlowText(&p->flow, FONT_REGULAR, 14, text, COLOR_FAINT);
    uiFlowNewLine(&p->flow);
}

static void drawExamples(Page *p, int sense)
{
    const KdExamples *all = &p->app->detail->examples;
    for (int i = 0; p->app->prefs.show_examples && i < all->count; i++) {
        if (all->items[i].sense != sense)
            continue;
        uiFlowNewLine(&p->flow);
        int top = p->flow.y;
        p->flow.left += 16;
        p->flow.x = p->flow.left;
        drawSentence(p, &all->items[i].japanese, p->px, COLOR_TEXT);
        drawSentence(p, &all->items[i].english, p->px - 3, COLOR_DIM);
        drawSentence(p, &all->items[i].spanish, p->px - 3, COLOR_DIM);
        drawAuthors(p, &all->items[i]);
        p->flow.y -= p->flow.line_h;  // The next piece begins a line of its own.
        p->flow.left -= 16;
        gfxFillRect(p->flow.left, top + 4, 3, p->flow.y + p->flow.line_h - top - 8, COLOR_SURFACE_HI);
    }
}

static void drawSense(Page *p, int index)
{
    const KdSense *s = &p->entry->senses[index];
    char number[16];
    snprintf(number, sizeof(number), "%d", index + 1);
    int left = p->flow.left;
    if (p->entry->sense_count > 1 && p->flow.y + p->flow.line_h > p->flow.top && p->flow.y < p->flow.bottom)
        fontDrawMiddle(FONT_BOLD, p->px, left - 34, (float)p->flow.y + (float)p->flow.line_h / 2.0f, number, COLOR_ACCENT);
    flowTags(p, s->pos, COLOR_SURFACE_HI, COLOR_DIM);
    flowTags(p, s->field, COLOR_SURFACE, COLOR_COMMON);
    flowTags(p, s->misc, COLOR_SURFACE, COLOR_ACCENT);
    flowTags(p, s->dialect, COLOR_SURFACE, COLOR_COMMON);
    drawLimits(p, s->only_kanji, p->entry->kanji);
    drawLimits(p, s->only_kana, p->entry->kana);
    if (p->flow.x > left)
        uiFlowNewLine(&p->flow);
    drawGlosses(p, s);
    for (int i = 0; i < s->notes.count; i++) {
        uiFlowNewLine(&p->flow);
        uiFlowText(&p->flow, FONT_REGULAR, p->px - 4, s->notes.items[i], COLOR_DIM);
    }
    drawLoans(p, s);
    drawSee(p, T("See"), &s->see);
    drawSee(p, T("Opposite"), &s->opposite);
    drawExamples(p, index);
    uiFlowNewLine(&p->flow);
    p->flow.y += 14;
}

static void drawSpanish(Page *p)
{
    const KdEntry *spanish = &p->app->detail->spanish;
    if (!p->app->prefs.show_spanish || spanish->sense_count == 0)
        return;
    uiFlowTag(&p->flow, T("Spanish"), COLOR_SURFACE_HI, COLOR_TEXT);
    uiFlowNewLine(&p->flow);
    for (int i = 0; i < spanish->sense_count; i++) {
        uiFlowText(&p->flow, FONT_REGULAR, p->px, "\xE2\x80\xA2 ", COLOR_ACCENT);
        drawGlosses(p, &spanish->senses[i]);
        uiFlowNewLine(&p->flow);
    }
}

static void drawRight(Page *p)
{
    int top = PAGE_TOP, bottom = appListBottom();
    int scroll = p->app->nav[p->app->nav_count - 1].scroll;
    int x = RIGHT_X + (p->entry->sense_count > 1 ? 34 : 0), w = gfxLayoutWidth() - MARGIN - 14 - x;
    p->flow = uiFlow(x, top + 10 - scroll, w, p->px + 14, top, bottom);
    uiHitAdd(RIGHT_X - 30, top, gfxLayoutWidth() - RIGHT_X + 30, bottom - top, HIT_LIST, 0);
    uiHitClip(top, bottom);
    for (int i = 0; i < p->entry->sense_count; i++)
        drawSense(p, i);
    drawSpanish(p);
    uiHitClip(-100000, 100000);
    p->app->page_height = p->flow.y + scroll - top + 20;
    uiDrawScrollBar(gfxLayoutWidth() - 16, top, bottom, scroll, p->app->page_height);
    gfxFillRect(0, 0, gfxLayoutWidth(), PAGE_TOP, COLOR_BG);
    gfxFillRect(0, bottom, gfxLayoutWidth(), FOOTER_H, COLOR_BG);
}

static void drawBarEnds(App *app)
{
    bool favorite = app->detail && app->detail->found && appIsFavorite(app, app->detail->entry.id);
    int x = MARGIN + 150;
    if (app->detail && app->detail->found) {
        uiDrawStar((float)x + 22.0f, 33.0f, 14.0f, favorite, favorite ? COLOR_ACCENT : COLOR_DIM);
        uiHitAdd(x, 6, 48, 54, HIT_FAVORITE, 0);
    }
    int w = uiPillWidth("Y", T("Search"));
    uiDrawPill(x + 62, 14, w, 38, "Y", T("Search"), false, HIT_SEARCH, 0);
    if (app->nav_count != 1)
        return;
    int count = appListCount(app, app->source), cursor = appList(app, app->source)->cursor;
    char place[32];
    snprintf(place, sizeof(place), "%d / %d", cursor + 1, count);
    float cx = (float)gfxLayoutWidth() / 2.0f;
    fontDrawCentered(FONT_BOLD, 18, cx, 33.0f, place, COLOR_DIM);
    if (cursor > 0) {
        gfxFillTriangleLeft((int)cx - 78, 25, 12, 16, COLOR_TEXT);
        uiHitAdd((int)cx - 108, 6, 60, 54, HIT_STEP, -1);
    }
    if (cursor + 1 < count) {
        gfxFillTriangleRight((int)cx + 66, 25, 12, 16, COLOR_TEXT);
        uiHitAdd((int)cx + 48, 6, 60, 54, HIT_STEP, 1);
    }
}

void uiDrawWordPage(App *app, uint64_t now_ns)
{
    const KdDb *core = app->worker ? kdWorkerDb(app->worker, KD_PACKAGE_CORE) : NULL;
    if (app->opened && app->status[KD_PACKAGE_CORE] != KD_DB_OK) {
        uiDrawNoData(app, false);
    } else if (app->detail && app->detail->found && core) {
        Page p = {.app = app, .core = core, .entry = &app->detail->entry, .px = bodyPx(app),
                  .chosen = app->nav[app->nav_count - 1].link};
        for (p.link = 0; p.link < app->link_count && app->links[p.link].kind == LINK_KANJI;)
            p.link++;  // The kanji are drawn after, over what scrolled.
        drawRight(&p);
        p.link = 0;
        drawLeft(&p);
    } else if (app->detail && !app->detail->found) {
        fontDrawCentered(FONT_BOLD, 26, (float)gfxLayoutWidth() / 2.0f, 320.0f, T("This word isn't in the dictionary."), COLOR_TEXT);
    } else {
        uiDrawSpinner((float)gfxLayoutWidth() / 2.0f, 340.0f, 22.0f, now_ns, COLOR_ACCENT);
    }
    uiDrawPageBar(app);
    drawBarEnds(app);
    uiDrawFooter(T("[^v] Scroll  [<>] Link  [A] Open link  [X] Favorite  [L][R] Word  [Y] Search  [B] Back  [+] Menu"));
}
