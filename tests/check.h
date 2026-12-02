// A minimal check macro shared by the host test files.
#pragma once

#include <stdio.h>

extern int g_failures;
extern int g_checks;

#define CHECK(cond)                                                                  \
    do {                                                                             \
        g_checks++;                                                                  \
        if (!(cond)) {                                                               \
            g_failures++;                                                            \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                            \
    } while (0)

#define FIXTURES "fixtures"  // Made by make_fixture.py, relative to tests/build.

void testVfs(void);
void testApp(void);
void testText(void);
void testKana(void);
void testDeinflect(void);
void testReader(void);
void testDb(void);
void testEntry(void);
void testKanji(void);
void testSearch(void);
void testHand(void);
void testUpdate(void);
void testDownload(void);
void testWorker(void);
void testApkg(void);
void testProperNames(void);
