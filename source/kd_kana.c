// SPDX-License-Identifier: AGPL-3.0-or-later
#include "kd_kana.h"

#include <string.h>

#define LONG_MARK ':'  // After a vowel written long (ō), in the plain letters.
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define LETTERS_MAX (KD_WORD_MAX / 3)
#define STEPS_MAX 4000  // Of all the readings tried; a text of many n's has too many.

typedef struct {
    const char *romaji, *kana;
} Syllable;

// Longer ones are looked for first (by length, not by place in the table).
static const Syllable SYLLABLES[] = {
    {"a", "あ"}, {"i", "い"}, {"u", "う"}, {"e", "え"}, {"o", "お"},
    {"ka", "か"}, {"ki", "き"}, {"ku", "く"}, {"ke", "け"}, {"ko", "こ"},
    {"kya", "きゃ"}, {"kyu", "きゅ"}, {"kyo", "きょ"}, {"kwa", "くゎ"}, {"kye", "きぇ"},
    {"ga", "が"}, {"gi", "ぎ"}, {"gu", "ぐ"}, {"ge", "げ"}, {"go", "ご"},
    {"gya", "ぎゃ"}, {"gyu", "ぎゅ"}, {"gyo", "ぎょ"}, {"gwa", "ぐゎ"},
    {"sa", "さ"}, {"shi", "し"}, {"si", "し"}, {"su", "す"}, {"se", "せ"}, {"so", "そ"},
    {"sha", "しゃ"}, {"shu", "しゅ"}, {"sho", "しょ"}, {"she", "しぇ"},
    {"sya", "しゃ"}, {"syu", "しゅ"}, {"syo", "しょ"},
    {"za", "ざ"}, {"ji", "じ"}, {"zi", "じ"}, {"zu", "ず"}, {"ze", "ぜ"}, {"zo", "ぞ"},
    {"ja", "じゃ"}, {"ju", "じゅ"}, {"jo", "じょ"}, {"je", "じぇ"},
    {"jya", "じゃ"}, {"jyu", "じゅ"}, {"jyo", "じょ"}, {"zya", "じゃ"}, {"zyu", "じゅ"}, {"zyo", "じょ"},
    {"ta", "た"}, {"chi", "ち"}, {"ti", "ち"}, {"tsu", "つ"}, {"tu", "つ"}, {"te", "て"}, {"to", "と"},
    {"cha", "ちゃ"}, {"chu", "ちゅ"}, {"cho", "ちょ"}, {"che", "ちぇ"},
    {"tya", "ちゃ"}, {"tyu", "ちゅ"}, {"tyo", "ちょ"}, {"cya", "ちゃ"}, {"cyu", "ちゅ"}, {"cyo", "ちょ"},
    {"tsa", "つぁ"}, {"tsi", "つぃ"}, {"tse", "つぇ"}, {"tso", "つぉ"}, {"thi", "てぃ"}, {"twu", "とぅ"},
    {"da", "だ"}, {"di", "ぢ"}, {"dzu", "づ"}, {"du", "づ"}, {"de", "で"}, {"do", "ど"}, {"dji", "ぢ"},
    {"dya", "ぢゃ"}, {"dyu", "ぢゅ"}, {"dyo", "ぢょ"}, {"dhi", "でぃ"}, {"dwu", "どぅ"},
    {"na", "な"}, {"ni", "に"}, {"nu", "ぬ"}, {"ne", "ね"}, {"no", "の"},
    {"nya", "にゃ"}, {"nyu", "にゅ"}, {"nyo", "にょ"},
    {"ha", "は"}, {"hi", "ひ"}, {"fu", "ふ"}, {"hu", "ふ"}, {"he", "へ"}, {"ho", "ほ"},
    {"hya", "ひゃ"}, {"hyu", "ひゅ"}, {"hyo", "ひょ"},
    {"fa", "ふぁ"}, {"fi", "ふぃ"}, {"fe", "ふぇ"}, {"fo", "ふぉ"}, {"fyu", "ふゅ"},
    {"ba", "ば"}, {"bi", "び"}, {"bu", "ぶ"}, {"be", "べ"}, {"bo", "ぼ"},
    {"bya", "びゃ"}, {"byu", "びゅ"}, {"byo", "びょ"},
    {"pa", "ぱ"}, {"pi", "ぴ"}, {"pu", "ぷ"}, {"pe", "ぺ"}, {"po", "ぽ"},
    {"pya", "ぴゃ"}, {"pyu", "ぴゅ"}, {"pyo", "ぴょ"},
    {"ma", "ま"}, {"mi", "み"}, {"mu", "む"}, {"me", "め"}, {"mo", "も"},
    {"mya", "みゃ"}, {"myu", "みゅ"}, {"myo", "みょ"},
    {"ya", "や"}, {"yu", "ゆ"}, {"yo", "よ"}, {"ye", "いぇ"},
    {"ra", "ら"}, {"ri", "り"}, {"ru", "る"}, {"re", "れ"}, {"ro", "ろ"},
    {"rya", "りゃ"}, {"ryu", "りゅ"}, {"ryo", "りょ"},
    {"wa", "わ"}, {"wi", "うぃ"}, {"we", "うぇ"}, {"wo", "を"}, {"wyi", "ゐ"}, {"wye", "ゑ"},
    {"va", "ゔぁ"}, {"vi", "ゔぃ"}, {"vu", "ゔ"}, {"ve", "ゔぇ"}, {"vo", "ゔぉ"}, {"vyu", "ゔゅ"},
    {"xa", "ぁ"}, {"xi", "ぃ"}, {"xu", "ぅ"}, {"xe", "ぇ"}, {"xo", "ぉ"}, {"xtsu", "っ"}, {"xtu", "っ"},
    {"xya", "ゃ"}, {"xyu", "ゅ"}, {"xyo", "ょ"}, {"xwa", "ゎ"}, {"xke", "ゖ"}, {"xka", "ゕ"},
};
#define SYLLABLE_MAX 4

typedef struct {
    const char *letters;
    char (*out)[KD_WORD_MAX];
    int count, steps;
    char kana[KD_WORD_MAX];
} Walk;

static const struct {
    uint32_t cp;
    char vowel;
} LONG_VOWELS[] = {
    {0x0101, 'a'}, {0x00E2, 'a'}, {0x012B, 'i'}, {0x00EE, 'i'}, {0x016B, 'u'}, {0x00FB, 'u'}, {0x0113, 'e'},
    {0x00EA, 'e'}, {0x014D, 'o'}, {0x00F4, 'o'}, {0x0100, 'a'}, {0x00C2, 'a'}, {0x012A, 'i'}, {0x00CE, 'i'},
    {0x016A, 'u'}, {0x00DB, 'u'}, {0x0112, 'e'}, {0x00CA, 'e'}, {0x014C, 'o'}, {0x00D4, 'o'},
};

static char longVowel(uint32_t cp)
{
    for (size_t i = 0; i < COUNT(LONG_VOWELS); i++)
        if (LONG_VOWELS[i].cp == cp)
            return LONG_VOWELS[i].vowel;
    return 0;
}

// Small letters, "o:" for ō, "'" and "-"; spaces are left out. False when there's something else.
static bool plainLetters(const char *text, char out[LETTERS_MAX])
{
    size_t size = strlen(text), count = 0;
    for (size_t at = 0; at < size;) {
        uint32_t cp;
        at += (size_t)kdDecode(text + at, size - at, &cp);
        if (cp == 0x2019)
            cp = '\'';
        char vowel = longVowel(cp);
        if (count + 2 >= LETTERS_MAX)
            return false;
        if (vowel) {
            out[count++] = vowel;
            out[count++] = LONG_MARK;
        } else if (cp >= 'A' && cp <= 'Z') {
            out[count++] = (char)(cp + 32);
        } else if ((cp >= 'a' && cp <= 'z') || cp == '\'' || cp == '-') {
            out[count++] = (char)cp;
        } else if (cp != ' ') {
            return false;
        }
    }
    out[count] = 0;
    return count > 0;
}

bool kdLooksRomaji(const char *text)
{
    char letters[LETTERS_MAX];
    return plainLetters(text, letters);
}

static bool isVowel(char c)
{
    return c != 0 && strchr("aiueo", c) != NULL;
}

static const Syllable *syllableAt(const char *letters, size_t length)
{
    for (size_t i = 0; i < COUNT(SYLLABLES); i++)
        if (strlen(SYLLABLES[i].romaji) == length && strncmp(SYLLABLES[i].romaji, letters, length) == 0)
            return &SYLLABLES[i];
    return NULL;
}

static void finish(Walk *w)
{
    for (int i = 0; i < w->count; i++)
        if (strcmp(w->out[i], w->kana) == 0)
            return;
    if (w->count < KD_ROMAJI_MAX)
        memcpy(w->out[w->count++], w->kana, KD_WORD_MAX);
}

static void walk(Walk *w, size_t at, size_t used);

// Goes on after adding kana and taking length letters.
static void add(Walk *w, size_t at, size_t used, const char *kana, size_t length)
{
    size_t size = strlen(kana);
    if (used + size >= KD_WORD_MAX)
        return;
    memcpy(w->kana + used, kana, size + 1);
    walk(w, at + length, used + size);
    w->kana[used] = 0;
}

// ō: おう, おお; ē: えい, ええ; the others, the same vowel again.
static void addLong(Walk *w, size_t at, size_t used)
{
    switch (at > 0 ? w->letters[at - 1] : 0) {
        case 'a': add(w, at, used, "あ", 1); break;
        case 'i': add(w, at, used, "い", 1); break;
        case 'u': add(w, at, used, "う", 1); break;
        case 'e':
            add(w, at, used, "い", 1);
            add(w, at, used, "え", 1);
            break;
        case 'o':
            add(w, at, used, "う", 1);
            add(w, at, used, "お", 1);
            break;
        default: break;
    }
}

static void addN(Walk *w, size_t at, size_t used)
{
    const char *s = w->letters + at;
    if (s[1] == '\'')
        add(w, at, used, "ん", 2);
    else if (s[1] == 'n' && (s[2] == 'n' || s[2] == 0))
        add(w, at, used, "ん", 2);
    else if (s[1] == 'n') {  // "konnichi" is こんにち; a keyboard's "kinnen" can be きんえん.
        add(w, at, used, "ん", 1);
        add(w, at, used, "ん", 2);
    } else if (!isVowel(s[1]))
        add(w, at, used, "ん", 1);
}

static bool isDoubled(const char *s)
{
    if (s[0] == 't' && s[1] == 'c' && s[2] == 'h')
        return true;
    return s[0] != 'n' && s[0] == s[1] && strchr("kstcpgzdbfhjrmvwy", s[0]) != NULL;
}

static void walk(Walk *w, size_t at, size_t used)
{
    const char *s = w->letters + at;
    if (++w->steps > STEPS_MAX || w->count >= KD_ROMAJI_MAX)
        return;
    if (*s == 0) {
        if (used > 0)
            finish(w);
        return;
    }
    if (*s == LONG_MARK) {
        addLong(w, at, used);
        return;
    }
    if (*s == '-') {
        add(w, at, used, used ? "ー" : "", 1);
        return;
    }
    if (*s == '\'') {
        add(w, at, used, "", 1);
        return;
    }
    size_t left = strlen(s);
    for (size_t length = left < SYLLABLE_MAX ? left : SYLLABLE_MAX; length > 0; length--) {
        const Syllable *found = syllableAt(s, length);
        if (!found)
            continue;
        add(w, at, used, found->kana, length);
        if (strcmp(found->romaji, "wa") == 0 && s[2] == 0)  // "konnichiwa" ends in は.
            add(w, at, used, "は", 2);
        break;
    }
    if (*s == 'n')
        addN(w, at, used);
    else if (*s == 'm' && (s[1] == 'b' || s[1] == 'p' || s[1] == 'm'))
        add(w, at, used, "ん", 1);
    else if (isDoubled(s))
        add(w, at, used, "っ", 1);
    // "shinyou": ん before a vowel or y, after the reading with に.
    bool after_n = at > 0 && s[-1] == 'n';
    if (*s == 'n' && !after_n && (isVowel(s[1]) || s[1] == 'y'))
        add(w, at, used, "ん", 1);
}

int kdRomajiToKana(const char *text, char out[KD_ROMAJI_MAX][KD_WORD_MAX])
{
    char letters[LETTERS_MAX];
    if (!plainLetters(text, letters))
        return 0;
    Walk w = {.letters = letters, .out = out};
    walk(&w, 0, 0);
    return w.count;
}
