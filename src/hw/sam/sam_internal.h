#ifndef SAM_INTERNAL_H
#define SAM_INTERNAL_H

/* sam_internal.h — private to src/hw/sam/. NOT a public header.
 *
 * File map:
 *   sam_uart.c   the port itself: crc, termios, open/close, send
 *   sam_lines.c  the protocol on top: line framing, button decode, monitor thread
 *
 * sam.h stays the only public surface (open/start/send/close + callbacks), so a
 * caller never needs to know the fd exists.
 */

#include "sam.h"

#include <pthread.h>
#include <stddef.h>

struct sam {
    int fd;
    int running;
    pthread_t thread;
    sam_callbacks cb;
    char line[256];
    size_t line_len;
};

/* One complete line, already stripped of CR/LF. Digits are the button bitmask;
 * anything else is informational. Implemented in sam_lines.c, called by the
 * monitor thread in the same file. */
void sam_handle_line(sam *s);

#endif /* SAM_INTERNAL_H */
