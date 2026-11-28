/* sam_lines.c — the SAM protocol: line framing, button decode, monitor thread.
 *
 * The RP2040 side sends one line per event. A line of digits is the button
 * bitmask (SAM_BTN_* in sam.h); anything else is informational text passed
 * through untouched. Keeping this apart from the port means the decode can be
 * exercised with a fake fd and no serial hardware.
 */

#define _POSIX_C_SOURCE 200809L

#include "sam_internal.h"

#include <poll.h>
#include <stdlib.h>
#include <unistd.h>

void sam_handle_line(sam *s)
{
    if (s == NULL || s->line_len == 0) {
        return;
    }
    s->line[s->line_len] = '\0';
    /* digit line = button state bitmask */
    char *end = NULL;
    long v = strtol(s->line, &end, 10);
    if (end != s->line && *end == '\0' && v >= 0 && v <= 255) {
        if (s->cb.on_button) {
            s->cb.on_button(s, (uint8_t)v, s->cb.user);
        }
    } else {
        if (s->cb.on_info) {
            s->cb.on_info(s, s->line, s->cb.user);
        }
    }
    s->line_len = 0;
}

static void *monitor_loop(void *arg)
{
    sam *s = arg;
    char buf[64];
    while (s->running) {
        struct pollfd pfd = { .fd = s->fd, .events = POLLIN };
        int pr = poll(&pfd, 1, 200);
        if (pr > 0 && (pfd.revents & POLLIN)) {
            ssize_t n = read(s->fd, buf, sizeof(buf));
            if (n > 0) {
                for (ssize_t i = 0; i < n; ++i) {
                    if (buf[i] == '\n' || buf[i] == '\r') {
                        sam_handle_line(s);
                    } else if (s->line_len < sizeof(s->line) - 1) {
                        s->line[s->line_len++] = (char)buf[i];
                    }
                }
            }
        }
    }
    return NULL;
}

int sam_start(sam *s)
{
    if (s == NULL || s->running) {
        return -1;
    }
    s->running = 1;
    return pthread_create(&s->thread, NULL, monitor_loop, s);
}
