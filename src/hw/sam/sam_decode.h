#ifndef SAM_DECODE_H
#define SAM_DECODE_H

/* sam_decode.h — what a SAM line means. Private to src/hw/sam/.
 *
 * Pure: a string in, a verdict out. No fd, no thread, no allocation, so the v1
 * protocol truth (a line of digits is the button bitmask, anything else is
 * informational text) is testable by itself.
 */

#include <stdint.h>

/* Returns 1 and writes *mask when line is a plain decimal button state in
 * 0..255, 0 otherwise (informational line). Nothing is written on 0. */
int sam_decode_button(const char *line, uint8_t *mask);

#endif /* SAM_DECODE_H */
