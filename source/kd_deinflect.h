// From a conjugated word to the dictionary forms it can come from, with Yomitan's rules.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "kd_text.h"

#define KD_DEINFLECT_MAX 256
#define KD_TRACE_MAX 16

typedef struct {
    char text[KD_WORD_MAX];
    uint32_t conditions;  // What the form must be (KD_COND_* bits); 0 for the text as it was.
    int16_t parent;       // The form it comes from, -1 for the first.
    int16_t rule;
    uint8_t steps;
} KdForm;

typedef struct {
    KdForm forms[KD_DEINFLECT_MAX];
    int count;
    bool cut;  // Some were left out.
} KdForms;

// All the forms of a key (kdNormalize); the first is the key itself.
void kdDeinflect(const char *key, KdForms *out);
// The transforms from the dictionary form outwards, as numbers for kdTransformName. How many.
int kdTrace(const KdForms *forms, int form, uint8_t trace[KD_TRACE_MAX]);
// "-た", "causative"... NULL past the last.
const char *kdTransformName(int transform);
int kdTransformCount(void);
// Whether a word of these conjugation classes (the flags of its form) can be a form with these conditions.
bool kdClassMatches(uint32_t conditions, uint32_t form_flags);
// The bits of a condition by its name ("v1", "adj-i"), 0 when it isn't a dictionary one. For the tests.
uint32_t kdConditionBits(const char *name);
