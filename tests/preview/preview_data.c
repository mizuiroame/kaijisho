// Downloading the dictionary, in the preview: Settings > Data and the screen without a dictionary, at rest, while
// downloading, after an error and when it's done, each control by button and by touch. The network is
// host_stubs.c's: g_preview_data is what the download "is doing", g_preview_data_asked what was asked of it.
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "buttons.h"
#include "datafetch.h"
#include "lang.h"
#include "languages.h"
#include "preview.h"
#include "ui_common.h"

#define DATA_ROW_NAMES 2
#define DATA_ROW_LOOK 3
#define DATA_ROW_DOWNLOAD 4
#define MB 1000000ll
#define REAL_CORE "kd2-core-20261201.db"
#define REAL_DATA "home/kaijisho/data"  // A link to data/out (preview.c).

extern DataStatus g_preview_data;
extern int g_preview_data_asked;

static DataRelease release(const char *date)
{
    DataRelease r = {.tag = "v9.9.9"};
    static const char *const PACKAGES[DATA_PACKAGES] = {"core", "examples", NULL, "names"};
    static const int64_t SIZES[DATA_PACKAGES] = {38 * MB, 2 * MB, 0, 21 * MB};
    for (int i = 0; i < DATA_PACKAGES; i++) {
        DataAsset *a = &r.assets[i];
        if (!PACKAGES[i])
            continue;
        snprintf(a->name, sizeof(a->name), "kd2-%s-%s.db.zst", PACKAGES[i], date);
        snprintf(a->date, sizeof(a->date), "%s", date);
        a->size = SIZES[i];
    }
    return r;
}

// The download's state changes as the thread would change it; the app takes it on its next turn.
static void become(App *app, DataState state, int64_t done, int64_t total, const char *error)
{
    g_preview_data.state = state;
    g_preview_data.done = done;
    g_preview_data.total = total;
    snprintf(g_preview_data.error, sizeof(g_preview_data.error), "%s", error ? T(error) : "");
    g_preview_data.serial++;
    app->notices = (Notices){0};
    turn(app);
}

static void asked(int what, const char *by)
{
    expect(g_preview_data_asked == what, by);
    g_preview_data_asked = 0;
}

// The texts the download says, at their longest: none may be cut.
static void noticeTexts(App *app)
{
    static const char *const TEXTS[] = {
        N_("There's a newer dictionary: Settings > Data downloads it."), N_("GitHub has no dictionary files for this version yet."),
        N_("There's a newer dictionary: Download gets it."), N_("The dictionary is up to date."),
        N_("The new dictionary is in place."), N_("The new dictionary couldn't be put in place on the SD card."),
        N_("The download was cancelled: nothing was changed."),
        N_("There isn't enough room on the SD card for the dictionary."),
        N_("The dictionary couldn't be written to the SD card: nothing was changed."),
        N_("The dictionary's file was damaged or wrong: nothing was changed."), N_("The dictionary couldn't be downloaded."),
    };
    for (size_t i = 0; i < sizeof(TEXTS) / sizeof(TEXTS[0]); i++) {
        app->notices = (Notices){0};
        appNotice(app, NOTICE_INFO, T(TEXTS[i]));
        uiTextsCut();
        draw(app);
        if (uiTextsCut())
            problem("a notice is cut", TEXTS[i]);
    }
    app->notices = (Notices){0};
}

static void openData(App *app)
{
    appMenuChoose(app, MENU_SETTINGS);
    app->settings_cursor = 2;
    press(app, HidNpadButton_A);
    expect(app->settings_page == SET_DATA, "Settings > Data");
}

// The optional proper names, not there yet: A or a tap downloads them with what's newer.
static void namesRow(App *app)
{
    openData(app);
    expect(!appHasNames(app), "no proper names yet");
    app->settings_cursor = DATA_ROW_NAMES;
    press(app, HidNpadButton_A);
    asked(4, "A on Proper names downloads them");
    tap(app, HIT_ROW, DATA_ROW_NAMES);
    asked(4, "a tap on Proper names downloads them");
    shot(app, "48-data-names");
    press(app, HidNpadButton_B);
    press(app, HidNpadButton_B);
}

// Settings > Data with the dictionary open: looking, a newer one found, downloading it, an error, done.
void dataScreens(App *app)
{
    g_preview_data = (DataStatus){.state = DATA_IDLE};
    app->data_known = false;
    app->data_told = false;
    openData(app);
    shot(app, "48-data-idle");
    app->settings_cursor = DATA_ROW_LOOK;
    press(app, HidNpadButton_A);
    asked(1, "A on Look for new data looks");
    tap(app, HIT_ROW, DATA_ROW_LOOK);
    asked(1, "a tap on Look for new data looks");
    become(app, DATA_CHECKING, 0, 0, NULL);
    shot(app, "48-data-looking");
    g_preview_data.release = release("20261215");
    g_preview_data.known = true;
    become(app, DATA_CHECKED, 0, 0, NULL);
    expect(app->notices.count == 1, "what the look found is said");
    shotKeep(app, "48-data-newer");
    app->settings_cursor = DATA_ROW_DOWNLOAD;
    press(app, HidNpadButton_A);
    asked(2, "A on Download downloads");
    tap(app, HIT_ROW, DATA_ROW_DOWNLOAD);
    asked(2, "a tap on Download downloads");
    become(app, DATA_DOWNLOADING, 17 * MB, 38 * MB, NULL);
    shot(app, "48-data-downloading");
    press(app, HidNpadButton_B);
    asked(3, "B stops the download");
    expect(app->panel == PANEL_SETTINGS && app->settings_page == SET_DATA, "and stays on Data");
    tap(app, HIT_ROW, DATA_ROW_DOWNLOAD);
    asked(3, "a tap on Download stops it");
    become(app, DATA_FAILED, 0, 0, N_("There isn't enough room on the SD card for the dictionary."));
    expect(app->notices.count == 1, "a failure is said");
    shotKeep(app, "48-data-error");
    become(app, DATA_CANCELLED, 0, 0, NULL);
    expect(app->notices.count == 1, "a cancel is said");
    memset(g_preview_data.ready, 0, sizeof(g_preview_data.ready));  // Nothing to rename: data/out is never touched.
    become(app, DATA_READY, 0, 0, NULL);
    settle(app);
    expect(app->opened && app->status[KD_PACKAGE_CORE] == KD_DB_OK, "the dictionary opens again");
    expect(g_preview_data.state == DATA_CHECKED, "what was ready is taken");
    openData(app);
    shotKeep(app, "48-data-done");
    noticeTexts(app);
    press(app, HidNpadButton_B);
    press(app, HidNpadButton_B);
    expect(app->panel == PANEL_NONE, "Settings closed");
    g_preview_data = (DataStatus){.state = DATA_IDLE, .serial = g_preview_data.serial + 1};
    app->data_known = false;
    turn(app);
}

static bool copyFile(const char *from, const char *to)
{
    static char buffer[1 << 16];
    FILE *in = fopen(from, "rb"), *out = fopen(to, "wb");
    size_t n;
    bool good = in && out;
    while (good && (n = fread(buffer, 1, sizeof(buffer), in)) > 0)
        good = fwrite(buffer, 1, n, out) == n;
    if (in)
        fclose(in);
    return out && fclose(out) == 0 && good;
}

// Without a dictionary: its download offered, under way, failed, and done (a real file put in place).
void noDataScreens(const char *language)
{
    static App app;
    char name[64];
    mkdir("home/dl", 0777);
    mkdir("home/dl/config", 0777);
    mkdir("home/dl/data", 0777);
    unlink("home/dl/data/" REAL_CORE);
    g_preview_data = (DataStatus){.state = DATA_IDLE};
    appInit(&app, "home/dl/config");
    expect(languageUse(language), "the language loads");
    settle(&app);
    expect(app.status[KD_PACKAGE_CORE] == KD_DB_MISSING, "no dictionary");
    shot(&app, "65-no-data-download");
    press(&app, HidNpadButton_A);
    asked(2, "A downloads the dictionary");
    tap(&app, HIT_DATA_DOWNLOAD, 0);
    asked(2, "a tap on its button downloads it");
    g_preview_data.release = release("20261201");
    g_preview_data.known = true;
    become(&app, DATA_CHECKED, 0, 0, NULL);
    shot(&app, "65-no-data-size");
    become(&app, DATA_DOWNLOADING, 0, 0, NULL);
    shot(&app, "66-no-data-asking");
    become(&app, DATA_DOWNLOADING, 23 * MB, 40 * MB, NULL);
    shot(&app, "66-no-data-downloading");
    press(&app, HidNpadButton_B);
    asked(3, "B stops the download");
    tap(&app, HIT_DATA_CANCEL, 0);
    asked(3, "a tap on Cancel stops it");
    press(&app, HidNpadButton_ZR);
    shot(&app, "66-no-data-kanji");
    press(&app, HidNpadButton_ZL);
    become(&app, DATA_FAILED, 0, 0, N_("The dictionary's file was damaged or wrong: nothing was changed."));
    shotKeep(&app, "67-no-data-error");
    expect(copyFile(REAL_DATA "/" REAL_CORE, "home/dl/data/" REAL_CORE ".part"), "a download's .part");
    snprintf(g_preview_data.ready[KD_PACKAGE_CORE], KD_FILE_NAME_MAX, "%s", REAL_CORE);
    become(&app, DATA_READY, 0, 0, NULL);
    settle(&app);
    expect(app.status[KD_PACKAGE_CORE] == KD_DB_OK, "the downloaded dictionary opens");
    expect(access("home/dl/data/" REAL_CORE ".part", F_OK) != 0, "its .part is gone");
    shotKeep(&app, "68-no-data-done");
    namesRow(&app);
    type(&app, "taberu");
    expect(app.results && app.results->count > 0, "and finds words");
    snprintf(name, sizeof(name), "68-no-data-search");
    shot(&app, name);
    appFree(&app);
    unlink("home/dl/data/" REAL_CORE);
    g_preview_data = (DataStatus){.state = DATA_IDLE};
}
