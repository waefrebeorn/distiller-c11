#ifndef TEST_HARNESS_H
#define TEST_HARNESS_H

/* test_harness.h — one definition of "this check failed".
 *
 * Twenty-one test files carried their own copy of the CHECK macro, its failures
 * counter and the ALL PASS / n FAILURES tail. That is the same duplication the
 * source tree was split to remove, and it drifted: some printed to stderr with the
 * line number, some printed to stdout without it, so a failure read differently
 * depending on which suite you ran.
 *
 * Included by the suite that owns it, never by src/. Each test binary is one
 * translation unit, so the counter is a plain static.
 */

#include <stdio.h>
#include <string.h>

static int failures;

/* Stop-at-the-end marker: every test still runs every check, like the copies did. */
#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, msg);                \
            failures++;                                                        \
        }                                                                      \
    } while (0)

#define CHECK_INT(got, want, msg)                                              \
    do {                                                                       \
        const long long g_ = (long long)(got), w_ = (long long)(want);         \
        if (g_ != w_) {                                                        \
            printf("FAIL %s:%d: %s (got %lld, want %lld)\n", __FILE__,         \
                   __LINE__, msg, g_, w_);                                     \
            failures++;                                                        \
        }                                                                      \
    } while (0)

#define CHECK_STR(got, want, msg)                                              \
    do {                                                                       \
        const char *g_ = (got), *w_ = (want);                                  \
        if (g_ == NULL || w_ == NULL || strcmp(g_, w_) != 0) {                 \
            printf("FAIL %s:%d: %s (got \"%s\", want \"%s\")\n", __FILE__,     \
                   __LINE__, msg, g_ ? g_ : "(null)", w_ ? w_ : "(null)");      \
            failures++;                                                        \
        }                                                                      \
    } while (0)

/* Print the summary and produce the exit status for main(). */
#define TEST_END(name)                                                         \
    (failures == 0 ? (printf("%s: ALL PASS\n", (name)), 0)                     \
                   : (printf("%s: %d FAILURE(S)\n", (name), failures), 1))

#endif /* TEST_HARNESS_H */
