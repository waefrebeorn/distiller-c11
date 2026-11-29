/* gallery_session.c — one visit to the panel: validate, present, decide, browse.
 *
 * The stages live in their own files (gallery_present.c, gallery_browse.c) and
 * this only orders them and owns the lifetime of the frame and the panel. That
 * ordering is the part worth reading here: a single-shot or --no-panel run never
 * opens the buttons, and a failed present never reaches the loop.
 */

#define _POSIX_C_SOURCE 200809L

#include "apps/gallery/gallery_session.h"

#include <stdio.h>
#include <stdlib.h>

#include "apps/gallery/gallery_session_internal.h"
#include "hw/einkdrv/einkdrv.h"
#include "hw/einkdrv/einkdrv_pi.h"

int gallery_session(const gallery_list *list, const gallery_opts *o)
{
    if (list == NULL || o == NULL || list->count == 0) {
        return 1;
    }
    uint8_t *frame = malloc(EPD_FRAME_BYTES);
    if (frame == NULL) {
        return 1;
    }

    gallery_visit v = {
        .list = list,
        .o = o,
        .frame = frame,
        .sel = (o->shot >= 0) ? (size_t)o->shot : 0,
        .show = !o->no_panel,
    };
    if (v.sel >= list->count) {
        v.sel = list->count - 1;
    }

    int rc = gallery_present(&v);
    if (rc != 0) {
        free(frame);
        return rc;
    }

    if (gallery_browse_wanted(&v)) {
        rc = gallery_browse(&v);
    }
    if (v.show) {
        einkdrv_pi_close();
    }
    free(frame);
    return rc;
}
