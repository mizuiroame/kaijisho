// What the app keeps on the card: lists of words, settings, and finding the databases.
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "kd_files.h"
#include "prefs.h"
#include "wordlist.h"

#define FOLDER "app_test"
#define LIST FOLDER "/list.txt"
#define SETTINGS FOLDER "/settings.txt"

static void writeText(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f) {
        fputs(text, f);
        fclose(f);
    }
}

static Word makeWord(int entry, const char *head)
{
    Word w = {.entry = entry, .when = 1700000000 + entry};
    snprintf(w.head, sizeof(w.head), "%s", head);
    snprintf(w.reading, sizeof(w.reading), "r\t%d", entry);
    snprintf(w.gloss, sizeof(w.gloss), "a\nb");
    return w;
}

static void testWordList(void)
{
    WordList a, b;
    remove(LIST);
    remove(LIST ".new");
    wordListInit(&a, LIST, 3);
    CHECK(wordListLoad(&a) && a.count == 0);
    for (int i = 1; i <= 4; i++) {
        Word w = makeWord(i, "食べる");
        CHECK(wordListAdd(&a, &w));
    }
    CHECK(a.count == 3 && a.items[0].entry == 4 && a.items[2].entry == 2 && wordListFind(&a, 1) < 0);
    CHECK(wordListAdd(&a, &a.items[2]) && a.count == 3 && a.items[0].entry == 2);  // One of its own, to the front.
    CHECK(wordListSave(&a) && access(LIST ".new", F_OK) != 0);
    wordListInit(&b, LIST, 3);
    CHECK(wordListLoad(&b) && b.count == 3 && b.items[0].entry == 2 && b.items[0].when == 1700000002);
    CHECK(strcmp(b.items[0].reading, "r 2") == 0 && strcmp(b.items[0].gloss, "a b") == 0);
    wordListRemove(&b, 0);
    wordListRemove(&b, 9);
    wordListRemove(&b, -1);
    CHECK(b.count == 2 && b.items[0].entry == 4);
    wordListClear(&b);
    CHECK(b.count == 0);
    CHECK(rename(LIST, LIST ".new") == 0 && wordListLoad(&b) && b.count == 3);  // Cut while saving.
    writeText(LIST, "# x\n5\t1\ta\tb\tc\nbad\n\t\t\t\t\n-1\t1\ta\tb\tc\n7x\t1\ta\tb\tc\n8\t1\t\tb\tc\n5\t1\tagain\tb\tc\n6\tz\ta\tb\tc\td\n9\t1");
    CHECK(wordListLoad(&b) && b.count == 2 && b.items[0].entry == 5 && b.items[1].entry == 6 && b.items[1].when == 0);
    wordListFree(&a);
    wordListFree(&b);
    wordListInit(&a, FOLDER "/no/such/list.txt", 3);
    CHECK(!wordListSave(&a));
    wordListFree(&a);
    wordListInit(&a, FOLDER, 3);  // A folder isn't a list.
    CHECK(!wordListLoad(&a));
    wordListFree(&a);
}

static void testPrefs(void)
{
    Prefs p, q;
    remove(SETTINGS);
    prefsDefaults(&p);
    CHECK(strcmp(p.language, "en") == 0 && p.keep_history && !p.start_english);
    CHECK(prefsLoad(&p, SETTINGS));  // None yet.
    p.accent = 3;
    p.text_size = 2;
    p.start_english = true;
    p.keep_history = false;
    snprintf(p.language, sizeof(p.language), "es");
    CHECK(prefsSave(&p, SETTINGS));
    prefsDefaults(&q);
    CHECK(prefsLoad(&q, SETTINGS) && memcmp(&p, &q, sizeof(p)) == 0);
    writeText(SETTINGS, "accent = 99\ntext_size = -1\n language = ../x\nclock_24h = yes\nnothing\n# accent = 2\nkeep_history=0\n");
    prefsDefaults(&q);
    CHECK(prefsLoad(&q, SETTINGS) && q.accent == 0 && q.text_size == 1 && strcmp(q.language, "en") == 0);
    CHECK(q.clock_24h && !q.keep_history);
    CHECK(!prefsSave(&p, FOLDER "/no/such/settings.txt"));
}

static void testFiles(void)
{
    char names[KD_PACKAGES][KD_FILE_NAME_MAX];
    CHECK(kdFilesFind(FIXTURES, names) && strcmp(names[KD_PACKAGE_CORE], "kd-core-20261201.db") == 0);
    CHECK(strcmp(names[KD_PACKAGE_SPANISH], "kd-spanish-20261201.db") == 0);
    CHECK(!kdFilesFind("no-such-folder", names) && names[KD_PACKAGE_CORE][0] == 0);
    writeText(FOLDER "/kd-core-20260101.db", "");
    writeText(FOLDER "/kd-core-20270101.db", "");
    writeText(FOLDER "/kd-core-20280101.db.part", "");
    writeText(FOLDER "/kd-core-99999999.dbx", "");
    writeText(FOLDER "/kd-core-999999999.db", "");
    CHECK(kdFilesFind(FOLDER, names) && strcmp(names[KD_PACKAGE_CORE], "kd-core-20270101.db") == 0);
    CHECK(names[KD_PACKAGE_EXAMPLES][0] == 0);
}

void testApp(void)
{
    mkdir(FOLDER, 0777);
    testWordList();
    testPrefs();
    testFiles();
}
