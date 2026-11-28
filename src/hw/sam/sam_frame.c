/* sam_frame.c — line framing for the SAM UART, with no OS in it.
 *
 * Separated from the monitor thread on purpose: framing is where the protocol
 * can be wrong in a way that looks like a hardware fault (a button that fires
 * twice, a line split across reads that never terminates), and that is worth
 * testing on a workstation rather than by pressing buttons on a panel.
 */

#include "sam_frame.h"

void sam_framer_init(sam_framer *f)
{
    if (f == NULL) {
        return;
    }
    f->line[0] = '\0';
    f->len = 0;
    f->overflow = 0;
    f->dropped = 0;
}

/* A terminator arrived: hand the line over unless it is empty or was too long. */
static void emit(sam_framer *f, sam_line_fn cb, void *user, size_t *emitted)
{
    if (f->overflow) {
        f->dropped++;
    } else if (f->len > 0 && cb != NULL) {
        f->line[f->len] = '\0';
        cb(user, f->line);
        (*emitted)++;
    }
    f->len = 0;
    f->overflow = 0;
    f->line[0] = '\0';
}

size_t sam_framer_feed(sam_framer *f, const char *buf, size_t n, sam_line_fn cb,
                       void *user)
{
    size_t emitted = 0;
    if (f == NULL || buf == NULL) {
        return 0;
    }
    for (size_t i = 0; i < n; ++i) {
        const char c = buf[i];
        if (c == '\n' || c == '\r') {
            /* CRLF: the \r emits and the \n finds an empty line, which is
             * ignored, so one event stays one callback. */
            emit(f, cb, user, &emitted);
        } else if (f->len < SAM_LINE_MAX - 1) {
            f->line[f->len++] = c;
        } else {
            f->overflow = 1;
        }
    }
    return emitted;
}
