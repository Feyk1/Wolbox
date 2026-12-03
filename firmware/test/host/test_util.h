#ifndef WOLBOX_TEST_UTIL_H
#define WOLBOX_TEST_UTIL_H

#include <stdio.h>

#define CHECK(condition)                                                     \
    do {                                                                     \
        if (!(condition)) {                                                  \
            (void)fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__,     \
                          __LINE__, #condition);                             \
            return 1;                                                        \
        }                                                                    \
    } while (0)

#define CHECK_EQ_U32(expected, actual)                                       \
    do {                                                                     \
        unsigned long expected_value = (unsigned long)(expected);            \
        unsigned long actual_value = (unsigned long)(actual);                \
        if (expected_value != actual_value) {                                \
            (void)fprintf(stderr,                                            \
                          "%s:%d: expected %lu, got %lu\n", __FILE__,        \
                          __LINE__, expected_value, actual_value);           \
            return 1;                                                        \
        }                                                                    \
    } while (0)

#endif /* WOLBOX_TEST_UTIL_H */
