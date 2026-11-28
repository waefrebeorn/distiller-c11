/* sam_decode.c — the v1 SAM protocol truth, in one place.
 *
 *   "1"    UP          "2" DOWN      "4" SELECT     "8" SHUTDOWN
 *   "3"    UP+DOWN (simultaneous presses are expressed as a sum)
 *   "255"  all buttons held
 *   "300"  NOT a button state — out of range, so it is informational text
 *
 * Anything that is not a bare decimal in range is an info message. That is v1's
 * behaviour and it is load-bearing: the RP2040 sends human-readable lines on the
 * same wire (version banners, errors), and treating a stray line as a button
 * press would move the selection under the user.
 */

#include "sam_decode.h"

#include <stdlib.h>

int sam_decode_button(const char *line, uint8_t *mask)
{
    if (line == NULL || line[0] == '\0') {
        return 0;
    }
    /* Reject anything with a sign or leading space: v1 sends a bare bitmask, so
     * "+4" or " 4" is a line we did not expect and should not act on. */
    if (line[0] < '0' || line[0] > '9') {
        return 0;
    }
    char *end = NULL;
    const long v = strtol(line, &end, 10);
    if (end == line || end == NULL || *end != '\0') {
        return 0;
    }
    if (v < 0 || v > 255) {
        return 0;
    }
    if (mask != NULL) {
        *mask = (uint8_t)v;
    }
    return 1;
}
