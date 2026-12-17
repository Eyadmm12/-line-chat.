/* Minimal test runner. Output: name|what|why|expected|PASS or FAIL */
#ifndef LC_TEST_UTIL_H
#define LC_TEST_UTIL_H

#include <stdio.h>

static int current_failed;
static int total_failed;

#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (!(cond)) {                                                               \
            current_failed = 1;                                                      \
            fprintf(stderr, "  check failed at %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                            \
    } while (0)

static void run_test(const char *name, void (*test)(void), const char *what,
                     const char *why, const char *expected)
{
    current_failed = 0;
    test();
    total_failed += current_failed;
    printf("%s|%s|%s|%s|%s\n", name, what, why, expected, current_failed ? "FAIL" : "PASS");
    fflush(stdout);
}

#define RUN(fn, what, why, expected) run_test(#fn, fn, what, why, expected)

#endif
