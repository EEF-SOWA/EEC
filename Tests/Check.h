#pragma once
#include <cstdio>

int& testFailures();
int& testChecks();

#define EEC_CHECK(cond, ...)                                                   \
    do {                                                                       \
        ++testChecks();                                                        \
        if (! (cond)) {                                                        \
            ++testFailures();                                                  \
            std::printf ("FAIL %s:%d: %s -- ", __FILE__, __LINE__, #cond);     \
            std::printf (__VA_ARGS__);                                         \
            std::printf ("\n");                                                \
        }                                                                      \
    } while (0)

void runDspTests();
void runRegistryTests();
void runLinkTests();
