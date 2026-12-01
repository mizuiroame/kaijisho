// Text, romaji and conjugations.
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "kd_deinflect.h"
#include "kd_kana.h"
#include "kd_text.h"

static bool normIs(const char *text, const char *expected)
{
    char key[KD_WORD_MAX];
    size_t size = kdNormalize(text, strlen(text), key);
    bool good = strcmp(key, expected) == 0 && size == strlen(expected);
    if (!good)
        fprintf(stderr, "key of %s: %s, not %s\n", text, key, expected);
    return good;
}

static void testNormalize(void)
{
    CHECK(normIs("食べる", "食べる"));
    CHECK(normIs("コーヒー", "こおひい"));
    CHECK(normIs("ｶﾞｯｺｳ", "がっこう"));
    CHECK(normIs("か\xE3\x82\x99っこう", "がっこう"));  // か and a combining voiced mark.
    CHECK(normIs("ＡＢＣ", "abc"));
    CHECK(normIs("ファースト・クラス", "ふぁあすとくらす"));
    CHECK(normIs(" 食 べる\xE3\x80\x80", "食べる"));
    CHECK(normIs("ヴァイオリン", "ゔぁいおりん"));
    CHECK(normIs("ンー", "んー"));
    CHECK(normIs("ー", "ー"));
    CHECK(normIs("・", "・"));  // Only dropped characters: kept.
    CHECK(normIs("〜", "~"));
    CHECK(normIs("ヾ", "ゞ"));
    CHECK(normIs("\xEF\xA8\x99", "神"));  // A compatibility kanji.
    CHECK(normIs("㌔", "きろ"));
    CHECK(normIs("", ""));
    char key[KD_WORD_MAX], longer[KD_WORD_MAX * 2];
    memset(longer, 'a', sizeof(longer));
    CHECK(kdNormalize(longer, sizeof(longer), key) == 0);
    CHECK(kdNormalize(longer, KD_WORD_MAX, key) == 0);
    CHECK(kdNormalize(longer, KD_WORD_MAX - 1, key) == KD_WORD_MAX - 1);
    CHECK(kdNormalize("あ\xFFい\xE3\x81", 8, key) > 0);  // Bad UTF-8 doesn't break it.
}

static void testUtf8(void)
{
    uint32_t cp;
    char out[8];
    CHECK(kdDecode("食", 3, &cp) == 3 && cp == 0x98DF);
    CHECK(kdDecode("食", 2, &cp) == 1 && cp == 0xFFFD);
    CHECK(kdDecode("\xC0\x80", 2, &cp) == 1 && cp == 0xFFFD);
    CHECK(kdDecode("\xED\xA0\x80", 3, &cp) == 1 && cp == 0xFFFD);
    CHECK(kdDecode("\xF0\xA0\xAE\x9F", 4, &cp) == 4 && cp == 0x20B9F);
    CHECK(kdDecode("", 0, &cp) == 0);
    for (uint32_t c = 1; c < 0x110000; c += 37) {
        int size = kdEncode(c, out);
        if (size > 0)
            CHECK(kdDecode(out, (size_t)size, &cp) == size && cp == c);
    }
    CHECK(kdEncode(0xD800, out) == 0 && kdEncode(0x110000, out) == 0);
    CHECK(kdCopy(out, 6, "食べる", 9) == 3 && strcmp(out, "食") == 0);
    CHECK(kdCopy(out, 8, "abc", 3) == 3 && kdCopy(out, 1, "abc", 3) == 0 && kdCopy(out, 0, "abc", 3) == 0);
    CHECK(kdIsKana(0x3042) && kdIsKana(0x30FC) && !kdIsKana('a') && kdIsKanji(0x98DF) && !kdIsKanji(0x3042));
    CHECK(kdIsJapanese(0x3005) && !kdIsJapanese(' '));
}

void testText(void)
{
    testUtf8();
    testNormalize();
}

// The readings separated by a space.
static bool romajiIs(const char *romaji, const char *expected)
{
    char out[KD_ROMAJI_MAX][KD_WORD_MAX], all[KD_ROMAJI_MAX * KD_WORD_MAX] = "";
    int count = kdRomajiToKana(romaji, out);
    for (int i = 0; i < count; i++) {
        strcat(all, i ? " " : "");
        strcat(all, out[i]);
    }
    bool good = strcmp(all, expected) == 0;
    if (!good)
        fprintf(stderr, "romaji %s: %s, not %s\n", romaji, all, expected);
    return good;
}

void testKana(void)
{
    CHECK(romajiIs("taberu", "たべる"));
    CHECK(romajiIs("gakkou", "がっこう"));
    CHECK(romajiIs("Tōkyō", "とうきょう とうきょお とおきょう とおきょお"));
    CHECK(romajiIs("sensê", "せんせい せんせえ"));
    CHECK(romajiIs("shinyou", "しにょう しんよう"));
    CHECK(romajiIs("shin'you", "しんよう"));
    CHECK(romajiIs("konnichiwa", "こんにちわ こんにちは こんいちわ こんいちは"));
    CHECK(romajiIs("onna", "おんな おんあ"));
    CHECK(romajiIs("onnna", "おんな"));
    CHECK(romajiIs("hon", "ほん"));
    CHECK(romajiIs("honn", "ほん"));
    CHECK(romajiIs("matcha", "まっちゃ"));
    CHECK(romajiIs("maccha", "まっちゃ"));
    CHECK(romajiIs("shimbun", "しんぶん"));
    CHECK(romajiIs("sinbun", "しんぶん"));
    CHECK(romajiIs("tizu", "ちず"));
    CHECK(romajiIs("huton", "ふとん"));
    CHECK(romajiIs("zyuu", "じゅう"));
    CHECK(romajiIs("ko-hi-", "こーひー"));
    CHECK(romajiIs("vaiorin", "ゔぁいおりん"));
    CHECK(romajiIs("kyou", "きょう"));
    CHECK(romajiIs("ohayou gozaimasu", "おはようございます"));
    CHECK(romajiIs("house", "ほうせ"));
    CHECK(romajiIs("take", "たけ"));
    CHECK(romajiIs("street", ""));
    CHECK(romajiIs("", ""));
    CHECK(romajiIs("-", ""));
    CHECK(romajiIs("'", ""));
    CHECK(romajiIs("ōi", "おうい おおい"));
    CHECK(romajiIs("食べru", ""));
    CHECK(kdLooksRomaji("taberu") && !kdLooksRomaji("食べる") && !kdLooksRomaji("") && !kdLooksRomaji("a1"));
    char many[400], out[KD_ROMAJI_MAX][KD_WORD_MAX];
    memset(many, 'n', sizeof(many) - 1);
    many[sizeof(many) - 1] = 0;
    CHECK(kdRomajiToKana(many, out) == 0);
    many[80] = 0;
    CHECK(kdRomajiToKana(many, out) <= KD_ROMAJI_MAX);
    for (int i = 0; i < 40; i++)
        memcpy(many + i * 2, "na", 2);
    CHECK(kdRomajiToKana(many, out) <= KD_ROMAJI_MAX);
}

// Whether form is term, with the condition and the transforms ("-ます|-た", "*" for any) wanted.
static bool isWanted(const KdForms *forms, int form, const char *term, const char *condition, const char *transforms)
{
    if (strcmp(forms->forms[form].text, term) != 0)
        return false;
    uint32_t conditions = forms->forms[form].conditions;
    if (condition[0] && conditions && !(conditions & kdConditionBits(condition)))
        return false;
    if (strcmp(transforms, "*") == 0)
        return true;
    uint8_t trace[KD_TRACE_MAX];
    char all[1024] = "";
    int count = kdTrace(forms, form, trace);
    for (int i = 0; i < count; i++) {
        strcat(all, i ? "|" : "");
        strcat(all, kdTransformName(trace[i]));
    }
    return strcmp(all, transforms) == 0;
}

static bool hasForm(const char *source, const char *term, const char *condition, const char *transforms)
{
    static KdForms forms;
    char key[KD_WORD_MAX], term_key[KD_WORD_MAX];
    kdNormalize(source, strlen(source), key);
    kdNormalize(term, strlen(term), term_key);
    kdDeinflect(key, &forms);
    CHECK(!forms.cut);
    for (int i = 0; i < forms.count; i++)
        if (isWanted(&forms, i, term_key, condition, transforms))
            return true;
    return false;
}

static void testYomitanCases(void)
{
    FILE *f = fopen("../yomitan_cases.tsv", "r");
    char line[1024];
    int count = 0, bad = 0;
    while (f && fgets(line, sizeof(line), f)) {
        if (line[0] == '#')
            continue;
        line[strcspn(line, "\n")] = 0;
        char *fields[5], *at = line;
        for (int i = 0; i < 5; i++)
            fields[i] = strsep(&at, "\t") ?: "";
        bool expected = strcmp(fields[0], "true") == 0;
        bool got = hasForm(fields[2], fields[1], fields[3], fields[4]);
        count++;
        if (got != expected) {
            bad++;
            fprintf(stderr, "Yomitan's case %s -> %s (%s, %s): %d\n", fields[2], fields[1], fields[3], fields[4], got);
        }
    }
    if (f)
        fclose(f);
    printf("Yomitan's cases: %d, different: %d\n", count, bad);
    CHECK(count > 1400 && bad == 0);
}

void testDeinflect(void)
{
    static KdForms forms;
    testYomitanCases();
    CHECK(hasForm("食べさせられた", "食べる", "v1", "causative|potential or passive|-た"));
    CHECK(hasForm("サボった", "サボる", "v5", "-た"));
    CHECK(kdClassMatches(0, 0));
    CHECK(!kdClassMatches(kdConditionBits("v1"), 0));
    CHECK(kdTransformName(-1) == NULL && kdTransformName(kdTransformCount()) == NULL);
    kdDeinflect("", &forms);
    CHECK(forms.count == 0);
    kdDeinflect("a", &forms);
    CHECK(forms.count == 1);
    char many[KD_WORD_MAX] = "";
    for (int i = 0; i < 28; i++)
        strcat(many, i % 2 ? "せら" : "れて");
    strcat(many, "た");
    kdDeinflect(many, &forms);
    CHECK(forms.count >= 1 && forms.count <= KD_DEINFLECT_MAX);
}
