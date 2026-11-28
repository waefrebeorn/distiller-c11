#ifndef SAM_INTERNAL_H
#define SAM_INTERNAL_H

/* sam_internal.h — private to src/hw/sam/. NOT a public header.
 *
 * File map (each file one responsibility, none needs the others' guts):
 *   sam_uart.c    the port: termios, open/close, send, CRC-8
 *   sam_frame.c   the framer: bytes -> complete lines        (no OS)
 *   sam_decode.c  the decode: a line -> button or info       (no OS)
 *   sam_lines.c   the monitor thread: poll/read, feeds the framer
 *
 * sam.h stays the only public surface (open/start/send/close + callbacks), so a
 * caller never needs to know the fd exists. The two middle files have no OS
 * dependency at all, which is why the protocol can be tested on a workstation.
 */

#include "sam.h"
#include "sam_frame.h"

#include <pthread.h>
#include <stddef.h>

struct sam {
    int fd;
    int running;
    pthread_t thread;
    sam_callbacks cb;
    sam_framer framer;
};

#endif /* SAM_INTERNAL_H */
