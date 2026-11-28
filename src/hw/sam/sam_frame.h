#ifndef SAM_FRAME_H
#define SAM_FRAME_H

/* sam_frame.h — the SAM line framer: bytes in, complete lines out.
 *
 * Private to src/hw/sam/. Deliberately free of any OS dependency: no fd, no
 * poll, no threads, no clock. The monitor thread owns the port and this owns the
 * protocol shape, which is what makes "does '1\r\n' mean the UP button" a test
 * that runs on any machine instead of only on the panel.
 */

#include <stddef.h>

#define SAM_LINE_MAX 256

typedef struct sam_framer {
    char line[SAM_LINE_MAX];
    size_t len;
    int overflow; /* a line arrived longer than the buffer: drop it whole */
    size_t dropped;
} sam_framer;

/* Called once per complete, non-empty line. The pointer is only valid for the
 * duration of the call. */
typedef void (*sam_line_fn)(void *user, const char *line);

void sam_framer_init(sam_framer *f);

/* Push n bytes. Emits every line the bytes complete, in order. Returns the
 * number of lines emitted.
 *
 * A line longer than SAM_LINE_MAX-1 is dropped rather than truncated: a cut
 * digit line ("12" arriving as "1") would be a plausible-looking wrong button,
 * and a protocol that silently invents presses is worse than one that drops a
 * message it cannot represent. Counted in dropped. */
size_t sam_framer_feed(sam_framer *f, const char *buf, size_t n, sam_line_fn cb,
                       void *user);

#endif /* SAM_FRAME_H */
