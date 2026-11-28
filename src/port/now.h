#ifndef PORT_NOW_H
#define PORT_NOW_H

/* port/now.h — the monotonic clock, once, for the whole tree.
 *
 * Four files had grown their own now_ms()/now_s(): the menu session, Bad Apple's
 * timing loop, the gallery timeout, and the panel bench. Header-only because
 * these are three-line functions and a TU per helper would be noise; `static
 * inline` still gives exactly one implementation.
 *
 * _POSIX_C_SOURCE must be set by the .c file before any include, so it is
 * deliberately not defined here.
 */

#include <time.h>

/* Milliseconds since an arbitrary point; only differences are meaningful. */
static inline long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

/* Seconds, for timeouts and idle policy. */
static inline long now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long)ts.tv_sec;
}

static inline void sleep_ms(long ms)
{
    if (ms <= 0) {
        return;
    }
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}


/* Seconds as a double, for the benchmarks: they print intervals and a coarse
 * integer clock would round their whole measurement. */
static inline double now_sec(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

#endif /* PORT_NOW_H */
