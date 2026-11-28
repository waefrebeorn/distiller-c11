#ifndef TOOL_TIME_H
#define TOOL_TIME_H

/* tool_time.h — the tool-side names for the clock in port/now.h.
 *
 * Kept as aliases rather than a second implementation: the tree had grown four
 * copies of now_ms()/now_s() (menu session, Bad Apple, gallery timeout, panel
 * bench), and the fix is one definition with the old names still working so
 * nothing has to be rewritten in a rush.
 *
 * _POSIX_C_SOURCE must be set by the .c file before any include, so it is
 * deliberately not defined here.
 */

#include "port/now.h"

static inline long tool_now_ms(void) { return now_ms(); }
static inline long tool_now_s(void) { return now_s(); }
static inline void tool_sleep_ms(long ms) { sleep_ms(ms); }

#endif /* TOOL_TIME_H */
