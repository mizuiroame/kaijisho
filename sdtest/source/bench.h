// The measures of the searches: what each kind takes and reads, with SQLite's cache empty and full.
// For the console's SD test (main.c) and the PC (tests/perf.c). Only reads the database.
#pragma once

#include <stdbool.h>

typedef struct {
    void (*line)(const char *text);  // A finished line of the report.
    bool (*stop)(void);              // Asked between two searches.
    double (*now_ms)(void);
} BenchHost;

// Measures the core database at path. False when it was stopped or the database doesn't open.
bool benchRun(const char *path, const BenchHost *host);
