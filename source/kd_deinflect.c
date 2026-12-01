// SPDX-License-Identifier: AGPL-3.0-or-later
// The walk is that of Yomitan's LanguageTransformer (GPL-3.0-or-later), with limits.
#include "kd_deinflect.h"

#include <string.h>

#include "kd_db.h"
#include "kd_rules_table.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define LAST_BYTES 3  // Every rule ends in a kana or kanji of 3 bytes.

static bool endsWith(const char *text, size_t size, const char *suffix, size_t suffix_size)
{
    return size >= suffix_size && memcmp(text + size - suffix_size, suffix, suffix_size) == 0;
}

// Whether the same rule was already applied to the same text on the way to form.
static bool isCycle(const KdForms *f, int form, int rule, const char *text)
{
    for (int i = form; i >= 0 && f->forms[i].parent >= 0; i = f->forms[i].parent)
        if (f->forms[i].rule == rule && strcmp(f->forms[f->forms[i].parent].text, text) == 0)
            return true;
    return false;
}

static void addForm(KdForms *f, int parent, int rule)
{
    const KdForm *from = &f->forms[parent];
    const KdRule *r = &KD_RULES[rule];
    size_t stem = strlen(from->text) - strlen(r->inflected), base = strlen(r->base);
    if (f->count >= KD_DEINFLECT_MAX || from->steps >= KD_TRACE_MAX || stem + base >= KD_WORD_MAX) {
        f->cut = true;
        return;
    }
    KdForm *to = &f->forms[f->count++];
    memcpy(to->text, from->text, stem);
    memcpy(to->text + stem, r->base, base + 1);
    to->conditions = r->out;
    to->parent = (int16_t)parent;
    to->rule = (int16_t)rule;
    to->steps = (uint8_t)(from->steps + 1);
}

// The first rule whose last letter is that of the text, or the number of rules (the table is sorted by it).
static size_t firstRule(const char *last)
{
    size_t low = 0, high = COUNT(KD_RULES);
    while (low < high) {
        size_t middle = (low + high) / 2;
        const char *inflected = KD_RULES[middle].inflected;
        if (memcmp(inflected + strlen(inflected) - LAST_BYTES, last, LAST_BYTES) < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

static void applyRules(KdForms *f, int form)
{
    const KdForm *from = &f->forms[form];
    size_t size = strlen(from->text);
    if (size < LAST_BYTES)
        return;
    const char *last = from->text + size - LAST_BYTES;
    for (size_t i = firstRule(last); i < COUNT(KD_RULES); i++) {
        const KdRule *r = &KD_RULES[i];
        size_t suffix = strlen(r->inflected);
        if (memcmp(r->inflected + suffix - LAST_BYTES, last, LAST_BYTES) != 0)
            break;
        if (from->conditions != 0 && (from->conditions & r->in) == 0)
            continue;
        if (!endsWith(from->text, size, r->inflected, suffix) || (r->whole && suffix != size))
            continue;
        if (!isCycle(f, form, (int)i, from->text))
            addForm(f, form, (int)i);
    }
}

void kdDeinflect(const char *key, KdForms *out)
{
    out->count = 0;
    out->cut = false;
    size_t size = strlen(key);
    if (size == 0 || size >= KD_WORD_MAX)
        return;
    KdForm *first = &out->forms[out->count++];
    memcpy(first->text, key, size + 1);
    first->conditions = 0;
    first->parent = first->rule = -1;
    first->steps = 0;
    for (int i = 0; i < out->count; i++)
        applyRules(out, i);
}

int kdTrace(const KdForms *forms, int form, uint8_t trace[KD_TRACE_MAX])
{
    int count = 0;
    for (int i = form; i >= 0 && forms->forms[i].parent >= 0 && count < KD_TRACE_MAX; i = forms->forms[i].parent)
        trace[count++] = KD_RULES[forms->forms[i].rule].transform;
    return count;
}

const char *kdTransformName(int transform)
{
    return transform >= 0 && transform < kdTransformCount() ? KD_TRANSFORMS[transform] : NULL;
}

int kdTransformCount(void)
{
    return (int)COUNT(KD_TRANSFORMS);
}

static const struct {
    const char *name;
    uint32_t condition, class;
} CLASSES[] = {
    {"v1", KD_COND_V1, KD_FLAG_V1}, {"v5", KD_COND_V5, KD_FLAG_V5},       {"vk", KD_COND_VK, KD_FLAG_VK},
    {"vs", KD_COND_VS, KD_FLAG_VS}, {"vz", KD_COND_VZ, KD_FLAG_VZ}, {"adj-i", KD_COND_ADJ_I, KD_FLAG_ADJ_I},
};

bool kdClassMatches(uint32_t conditions, uint32_t form_flags)
{
    if (conditions == 0)
        return true;
    for (size_t i = 0; i < COUNT(CLASSES); i++)
        if ((conditions & CLASSES[i].condition) && (form_flags & CLASSES[i].class))
            return true;
    return false;
}

uint32_t kdConditionBits(const char *name)
{
    if (strcmp(name, "v1d") == 0)
        return KD_COND_V1D;
    if (strcmp(name, "v5d") == 0)
        return KD_COND_V5D;
    for (size_t i = 0; i < COUNT(CLASSES); i++)
        if (strcmp(CLASSES[i].name, name) == 0)
            return CLASSES[i].condition;
    return 0;
}
