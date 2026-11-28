/* eink_pi.c — the render-pipeline C ABI (what the ctypes binding calls).
 *
 * Kept out of the driver transport on purpose: this is "gray/rgb pixels in,
 * packed 1-bit frame out", with no SPI, no GPIO, no panel session. Python
 * binds these when it needs the C11 dither+pack path without owning a panel
 * handle; the device menu binary calls eink.c directly.
 */

#include <stddef.h>
#include <stdint.h>

#include "eink.h"

eink_frame *eink_pi_create(size_t w, size_t h)
{
    return eink_create(w, h);
}

void eink_pi_free(eink_frame *f)
{
    eink_free(f);
}

size_t eink_pi_packed_size(const eink_frame *f)
{
    return eink_packed_size(f);
}

long eink_pi_render_gray(eink_frame *f, const uint8_t *gray, uint8_t *out)
{
    return eink_render_gray(f, gray, out);
}

long eink_pi_render_rgb(eink_frame *f, const uint8_t *rgb, uint8_t *out)
{
    return eink_render_rgb(f, rgb, out);
}

/* Dither mode: 0 = Bayer 8x8, 1 = Floyd-Steinberg, 2 = threshold. */
void eink_pi_set_mode(eink_frame *f, int mode)
{
    if (f != NULL) {
        eink_set_dither_mode(f, (enum eink_dither)mode);
    }
}
