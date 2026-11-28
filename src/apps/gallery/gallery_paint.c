/* gallery_paint.c — first paint per waveform, and the PBM dump used to check it.
 *
 * Kept out of gallery_session.c so the browse loop reads as session logic and
 * the waveform decision reads as a decision. The three moves belong to the
 * driver, not the viewer: partial (interaction, ~0.6 s), 4G (grey levels, ~6 s),
 * boot (slate then partial, ~6 s). Only one of them is right for a photo, and it
 * is the one that surprised us.
 */

#include "apps/gallery/gallery_paint.h"

#include <stdio.h>

#include "hw/einkdrv/einkdrv.h"
#include "hw/einkdrv/einkdrv_pi.h"

int gallery_first_paint(const uint8_t *frame, gallery_wave wave)
{
    switch (wave) {
    case GALLERY_WAVE_BOOT:
        if (einkdrv_pi_boot() != 0) {
            return -1;
        }
        return einkdrv_pi_display_partial(frame);
    case GALLERY_WAVE_4G:
        return einkdrv_pi_refresh_quality(frame);
    case GALLERY_WAVE_FAST:
    default:
        if (einkdrv_pi_init_fast() != 0) {
            return -1;
        }
        return einkdrv_pi_display(frame);
    }
}

void gallery_save_pbm(const char *path, const uint8_t *frame)
{
    if (path == NULL || frame == NULL) {
        return;
    }
    FILE *out = fopen(path, "wb");
    if (out == NULL) {
        return;
    }
    fprintf(out, "P4\n%u %u\n", (unsigned)EPD_WIDTH, (unsigned)EPD_HEIGHT);
    fwrite(frame, 1, EPD_FRAME_BYTES, out);
    fclose(out);
}
