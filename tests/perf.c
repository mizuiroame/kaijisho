// The SD test's measures on the PC, whose times aren't the console's but whose reads are. perf CORE_DATABASE
#include <stdio.h>
#include <time.h>

#include "bench.h"

static void showLine(const char *text)
{
    printf("%s\n", text);
}

static bool neverStop(void)
{
    return false;
}

static double nowMs(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e3 + (double)ts.tv_nsec / 1e6;
}

int main(int argc, char **argv)
{
    static const BenchHost HOST = {showLine, neverStop, nowMs};
    return argc > 1 && benchRun(argv[1], &HOST) ? 0 : 1;
}
