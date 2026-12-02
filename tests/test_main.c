#include "check.h"

int g_failures;
int g_checks;

int main(void)
{
    testVfs();
    testApp();
    testText();
    testKana();
    testDeinflect();
    testReader();
    testDb();
    testEntry();
    testKanji();
    testSearch();
    testHand();
    testUpdate();
    testDownload();
    testWorker();
    testApkg();
    testProperNames();
    printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
