// Smallest test helper that is enough here, to avoid a dependency.
#pragma once

#include <cmath>
#include <cstdio>

inline int g_failures = 0;

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            ++g_failures;                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition); \
        }                                                                       \
    } while (false)

inline bool close_to(float a, float b, float tolerance = 1e-3f) {
    return std::fabs(a - b) <= tolerance;
}

inline int test_result() {
    if (g_failures == 0) std::puts("ok");
    return g_failures == 0 ? 0 : 1;
}
