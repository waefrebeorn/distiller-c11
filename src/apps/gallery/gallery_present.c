/* gallery_present.c — get the first page onto the glass.
 *
 * Everything that has to be right *before* the user sees anything: open the
 * panel at all, decode the selected image, paint it on the requested waveform,
 * and honour --save for host inspection. Failures here are exit code 2 because
 * the session never started: no page, so no browsing.
 *
 * The waveform is passed through rather than decided here — the caller asked for
 * it, and the choice is documented in gallery_paint.h.
 */

#define _POSIX_C_SOURCE 200809L

#include "apps/gallery/gallery_session_internal.h"

#include <stdio.h>

#include "apps/gallery/gallery_paint.h"
#include "apps/gallery/gallery_scan.h"
#include "apps/gallery/gallery_view.h"
#include "hw/einkdrv/einkdrv.h"
#include "hw/einkdrv/einkdrv_pi.h"

int gallery_present(gallery_visit *v)
{
    char err[128];
    if (v->show && einkdrv_pi_open() != 0) {
        fprintf(stderr, "gallery: panel unavailable\n");
        return 2;
    }
    if (gallery_render(v->list->paths[v->sel], EPD_WIDTH, EPD_HEIGHT, v->frame,
                       EPD_FRAME_BYTES, err, sizeof(err)) != 0) {
        fprintf(stderr, "gallery: %s\n", err);
        if (v->show) {
            einkdrv_pi_close();
        }
        return 2;
    }
    /* A partial first paint is only correct when we know what the glass holds.
     * Without a recorded baseline (first run after a power cycle, cache deleted)
     * the honest move is the slate, even if the caller asked for speed. */
    gallery_wave wave = v->o->wave;
    if (wave == GALLERY_WAVE_FAST && !einkdrv_pi_has_baseline()) {
        fprintf(stderr, "gallery: no baseline recorded, slating first"); 
        fprintf(stderr, "\n");
        wave = GALLERY_WAVE_BOOT;
    }
    if (v->show && gallery_first_paint(v->frame, wave) != 0) {
        fprintf(stderr, "gallery: first paint failed\n");
        einkdrv_pi_close();
        return 2;
    }
    fprintf(stderr, "gallery: %zu/%zu %s\n", v->sel, v->list->count,
            gallery_basename(v->list->paths[v->sel]));

    if (v->o->save_path != NULL) {
        gallery_save_pbm(v->o->save_path, v->frame);
    }
    return 0;
}
