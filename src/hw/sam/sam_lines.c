/* sam_lines.c — the monitor thread: the only file in this module that needs POSIX.
 *
 * Its whole job is to move bytes from the port into the framer and turn complete
 * lines into callbacks. The two decisions worth caring about — where a line ends
 * (sam_frame.c) and what a line means (sam_decode.c) — are outside, so a bug
 * report like "the DOWN button sometimes moves twice" is answered by a host test
 * rather than by watching a panel.
 */

#define _POSIX_C_SOURCE 200809L

#include "sam_internal.h"

#include <poll.h>
#include <stdint.h>
#include <unistd.h>

#include "sam_decode.h"

static void dispatch(void *user, const char *line)
{
    sam *s = user;
    uint8_t mask = 0;
    if (sam_decode_button(line, &mask)) {
        if (s->cb.on_button != NULL) {
            s->cb.on_button(s, mask, s->cb.user);
        }
        return;
    }
    if (s->cb.on_info != NULL) {
        s->cb.on_info(s, line, s->cb.user);
    }
}

static void *monitor_loop(void *arg)
{
    sam *s = arg;
    char buf[64];
    while (s->running) {
        struct pollfd pfd = { .fd = s->fd, .events = POLLIN };
        const int pr = poll(&pfd, 1, 200);
        if (pr > 0 && (pfd.revents & POLLIN)) {
            const ssize_t n = read(s->fd, buf, sizeof(buf));
            if (n > 0) {
                (void)sam_framer_feed(&s->framer, buf, (size_t)n, dispatch, s);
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
    sam_framer_init(&s->framer);
    s->running = 1;
    return pthread_create(&s->thread, NULL, monitor_loop, s);
}
