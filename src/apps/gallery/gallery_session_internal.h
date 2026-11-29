#ifndef GALLERY_SESSION_INTERNAL_H
#define GALLERY_SESSION_INTERNAL_H

/* gallery_session_internal.h — private to the gallery's session TUs.
 *
 * File map:
 *   gallery_session.c   the visit: validate, present, decide, browse, tear down
 *   gallery_present.c   open the panel, render the first frame, paint it
 *   gallery_browse.c    the input loop once the page is up
 *
 * The three share one small struct because they are stages of a single visit and
 * threading the same five values through every call would be noise. It holds the
 * frame buffer, so nothing below allocates per keypress.
 */

#include <stddef.h>
#include <stdint.h>

#include "apps/gallery/gallery_options.h"
#include "apps/gallery/gallery_scan.h"

typedef struct gallery_visit {
    const gallery_list *list;
    const gallery_opts *o;
    uint8_t *frame; /* EPD_FRAME_BYTES, owned by gallery_session() */
    size_t sel;     /* index into list, or list->count for the "back" row */
    int show;       /* 0 when the panel must not be touched */
} gallery_visit;

/* Open the panel (when showing), render the selected image, first-paint it on the
 * requested waveform, honour --save. Returns 0, or the session's exit code (2). */
int gallery_present(gallery_visit *v);

/* Browse: buttons from appkeys, partial repaint per move, --timeout. Returns 0. */
int gallery_browse(gallery_visit *v);

/* 1 when this visit should enter the browse loop (a real panel showing and no
 * single-shot request). */
int gallery_browse_wanted(const gallery_visit *v);

#endif /* GALLERY_SESSION_INTERNAL_H */
