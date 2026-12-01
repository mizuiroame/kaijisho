// SPDX-License-Identifier: AGPL-3.0-or-later
#include "kd_text.h"

#include <stdlib.h>
#include <string.h>

#include "kd_nfkc_table.h"

#define REPLACEMENT 0xFFFDu
#define PROLONGED 0x30FCu
#define MIDDLE_DOT 0x30FBu
#define WAVE_DASH 0x301Cu
#define KATAKANA_TO_HIRAGANA 0x60u
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

int kdDecode(const char *s, size_t size, uint32_t *cp)
{
    const unsigned char *u = (const unsigned char *)s;
    *cp = REPLACEMENT;
    if (size == 0)
        return 0;
    if (u[0] < 0x80) {
        *cp = u[0];
        return 1;
    }
    int extra = u[0] >= 0xF0 && u[0] < 0xF5 ? 3 : u[0] >= 0xE0 && u[0] < 0xF0 ? 2 : u[0] >= 0xC2 && u[0] < 0xE0 ? 1 : 0;
    if (extra == 0 || (size_t)extra >= size)
        return 1;
    uint32_t value = u[0] & (0x3F >> extra);
    for (int i = 1; i <= extra; i++) {
        if ((u[i] & 0xC0) != 0x80)
            return 1;
        value = value << 6 | (u[i] & 0x3F);
    }
    static const uint32_t SMALLEST[4] = {0, 0x80, 0x800, 0x10000};
    if (value < SMALLEST[extra] || value > 0x10FFFF || (value >= 0xD800 && value < 0xE000))
        return 1;
    *cp = value;
    return extra + 1;
}

int kdEncode(uint32_t cp, char *out)
{
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp < 0xE000))
        return 0;
    if (cp < 0x80) {
        out[0] = (char)cp;
        return 1;
    }
    int extra = cp < 0x800 ? 1 : cp < 0x10000 ? 2 : 3;
    static const unsigned char LEAD[4] = {0, 0xC0, 0xE0, 0xF0};
    out[0] = (char)(LEAD[extra] | cp >> (6 * extra));
    for (int i = 1; i <= extra; i++)
        out[i] = (char)(0x80 | (cp >> (6 * (extra - i)) & 0x3F));
    return extra + 1;
}

size_t kdCopy(char *out, size_t out_size, const char *text, size_t size)
{
    if (out_size == 0)
        return 0;
    size_t length = size < out_size - 1 ? size : out_size - 1;
    if (length < size)
        while (length > 0 && ((unsigned char)text[length] & 0xC0) == 0x80)
            length--;
    memcpy(out, text, length);
    out[length] = 0;
    return length;
}

bool kdIsKana(uint32_t cp)
{
    return (cp >= 0x3041 && cp <= 0x3096) || (cp >= 0x309D && cp <= 0x309F) || (cp >= 0x30A1 && cp <= 0x30FA) ||
           (cp >= 0x30FC && cp <= 0x30FF) || (cp >= 0x31F0 && cp <= 0x31FF) || (cp >= 0xFF66 && cp <= 0xFF9F);
}

bool kdIsKanji(uint32_t cp)
{
    return (cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0x3400 && cp <= 0x4DBF) || (cp >= 0xF900 && cp <= 0xFAFF) ||
           (cp >= 0x20000 && cp <= 0x3FFFF);
}

bool kdIsJapanese(uint32_t cp)
{
    return kdIsKana(cp) || kdIsKanji(cp) || (cp >= 0x3005 && cp <= 0x3007) || (cp >= 0x303B && cp <= 0x303C);
}

static int byCodepoint(const void *key, const void *item)
{
    uint32_t cp = *(const uint32_t *)key, other = ((const KdNfkc *)item)->cp;
    return cp < other ? -1 : cp > other;
}

// The NFKC characters, joining a kana and its voiced mark.
typedef struct {
    uint32_t cp[KD_WORD_MAX];
    size_t count;
    bool full;
} Composed;

static void addComposed(Composed *c, uint32_t cp)
{
    if (c->count > 0)
        for (size_t i = 0; i < COUNT(KD_COMPOSED); i++)
            if (KD_COMPOSED[i].base == c->cp[c->count - 1] && KD_COMPOSED[i].mark == cp) {
                c->cp[c->count - 1] = KD_COMPOSED[i].both;
                return;
            }
    if (c->count < KD_WORD_MAX)
        c->cp[c->count++] = cp;
    else
        c->full = true;
}

static void addMapped(Composed *c, uint32_t cp)
{
    const KdNfkc *found = bsearch(&cp, KD_NFKC, COUNT(KD_NFKC), sizeof(KD_NFKC[0]), byCodepoint);
    if (!found) {
        addComposed(c, cp);
        return;
    }
    size_t size = strlen(found->text);
    for (size_t at = 0; at < size;) {
        uint32_t part;
        at += (size_t)kdDecode(found->text + at, size - at, &part);
        addComposed(c, part);
    }
}

static uint32_t vowelOf(uint32_t kana)
{
    // Hiragana U+3041..U+3096 by column: a, i, u, e, o; "-" for ん.
    static const char COLUMNS[] = "aaiiuueeooaaiiuueeooaaiiuueeooaaiiuuueeooaiueoaaaiiiuuueeeoooaiueoaauuooaiueoaaieo-uae";
    if (kana < 0x3041 || kana > 0x3096)
        return 0;
    switch (COLUMNS[kana - 0x3041]) {
        case 'a': return 0x3042;
        case 'i': return 0x3044;
        case 'u': return 0x3046;
        case 'e': return 0x3048;
        case 'o': return 0x304A;
        default: return 0;
    }
}

static uint32_t foldCase(uint32_t cp)
{
    if ((cp >= 0x30A1 && cp <= 0x30F6) || cp == 0x30FD || cp == 0x30FE)
        return cp - KATAKANA_TO_HIRAGANA;
    if (cp >= 'A' && cp <= 'Z')
        return cp + 32;
    return cp == WAVE_DASH ? '~' : cp;
}

static size_t writeAll(const uint32_t *cps, size_t count, char out[KD_WORD_MAX])
{
    size_t size = 0;
    for (size_t i = 0; i < count; i++) {
        char bytes[4];
        size_t n = (size_t)kdEncode(cps[i], bytes);
        if (size + n >= KD_WORD_MAX)
            return 0;
        memcpy(out + size, bytes, n);
        size += n;
    }
    out[size] = 0;
    return size;
}

size_t kdNormalize(const char *text, size_t size, char out[KD_WORD_MAX])
{
    Composed composed = {.count = 0};
    out[0] = 0;
    for (size_t at = 0; at < size && !composed.full;) {
        uint32_t cp;
        at += (size_t)kdDecode(text + at, size - at, &cp);
        if (cp != 0)
            addMapped(&composed, cp);
    }
    if (composed.full)
        return 0;
    uint32_t key[KD_WORD_MAX], last = 0;
    size_t count = 0;
    for (size_t i = 0; i < composed.count; i++) {
        uint32_t cp = foldCase(composed.cp[i]);
        if (cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == MIDDLE_DOT)
            continue;
        uint32_t vowel = cp == PROLONGED ? vowelOf(last) : 0;
        last = key[count++] = vowel ? vowel : cp;
    }
    return count ? writeAll(key, count, out) : writeAll(composed.cp, composed.count, out);
}
