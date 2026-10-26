#include "Check.h"

int& testFailures() { static int n = 0; return n; }
int& testChecks()   { static int n = 0; return n; }

int main()
{
    runDspTests();
    runRegistryTests();
    runLinkTests();
    std::printf ("%d checks, %d failures\n", testChecks(), testFailures());
    return testFailures() == 0 ? 0 : 1;
}
