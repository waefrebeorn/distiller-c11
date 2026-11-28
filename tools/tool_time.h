#ifndef TOOL_TIME_H
#define TOOL_TIME_H

/* tool_time.h — the two clock helpers every panel tool needs.
 *
 * Header-only because they are four lines each and a TU per helper would be
 * noise; both are `static inline`, so including this in several tools costs
 * nothing and there is still exactly one implementation.
 */

/* _POSIX_C_SOURCE must be set by the .c file before any include, so it is
 * deliberately not defined here. */
#include <time.h>

static inline long tool_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

static inline void tool_sleep_ms(long ms)
{
    if (ms <= 0) {
        return;
    }
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

#endif /* TOOL_TIME_H */
