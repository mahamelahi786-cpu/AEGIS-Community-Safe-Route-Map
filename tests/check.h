#pragma once
#include <iostream>

// Minimal test helper: counts failed checks and prints PASS at the end.
static int g_failed = 0;

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            std::cout << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; \
            g_failed++; \
        } \
    } while (0)

#define TEST_DONE() \
    do { \
        if (g_failed == 0) std::cout << "PASS\n"; \
        else std::cout << g_failed << " check(s) failed\n"; \
        return g_failed; \
    } while (0)
