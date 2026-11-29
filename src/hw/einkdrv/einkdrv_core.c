/* einkdrv_core.c — driver lifecycle and the tunables that shape its policy.
 *
 * What is left here is the session context and the policy knobs that change how
 * the panel behaves between frames (PLL, per-frame re-arm, ghosting interval).
 * The byte rule lives in einkdrv_io.c, the drive in einkdrv_refresh.c and the
 * baseline in einkdrv_display.c.
 */

#define _POSIX_C_SOURCE 200809L
#include "einkdrv_internal.h"

#include "port/now.h"

#include "einkdrv_baseline.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

einkdrv *einkdrv_create(const einkdrv_ops *ops)
{
    if (ops == NULL || ops->spi_write == NULL || ops->delay_ms == NULL) {
        return NULL;
    }
    einkdrv *d = calloc(1, sizeof(*d));
    if (d == NULL) {
        return NULL;
    }
    d->ops = *ops;
    /* If a previous session recorded what it drove, that is the panel's real
     * page and every partial transition computed against it is correct. Without
     * it, oldData starts all-black, exactly like the SDK, and callers must slate
     * before their first paint (that is what boot() is for). */
    if (einkdrv_baseline_load(d->last_frame, EPD_FRAME_BYTES)) {
        d->baseline_known = 1;
    }
    /* Match the SDK exactly: oldData starts ALL-BLACK with a valid baseline
     * (pic_display writes 0x10 = oldData, 0x13 = new_data), so the first
     * display drives black -> content, which is how the panel really boots
     * (it never white-refreshes on its own). */
    memset(d->last_frame, 0x00, EPD_FRAME_BYTES);
    d->has_frame = 1;
    d->partial_count = 0;
    d->full_interval = 5; /* ghosting hygiene: full refresh every 5 partials */
    /* ...but only after this much time, so rapid interactive navigation
     * never flashes the panel mid-scroll. */
    d->full_interval_min_ms = 2000;
    /* Re-arm the partial waveform before every drive. Measured on the panel:
     * without it, each one-pass partial leaves its band behind, so walking a
     * selection down the menu accumulates ghost bands (4 stuck rows after 8
     * moves); with it, exactly one row inverts and the page stays clean. The
     * cost is the 0xE0/0xE5/0x50 re-arm, ~180 ms on top of the 430 ms drive
     * (612 ms measured per frame). */
    d->rearm = 1;
    d->last_full_ms = now_ms(); /* create counts as a recent full */
    return d;
}

int einkdrv_has_baseline(const einkdrv *d)
{
    return (d != NULL) ? d->baseline_known : 0;
}

void einkdrv_free(einkdrv *d)
{
    free(d);
}

/* Set the PLL frame-rate register (0x30). Default 0x09 (~44Hz); the UC8253
 * family supports up to 200Hz (0x0A=50, 0x0C=67, 0x0E=100, 0x10=200). Higher
 * = same waveform LUT in fewer ms but less drive per phase (check contrast
 * and ghosting on the glass). Panel must already be powered. */
int einkdrv_set_pll(einkdrv *d, uint8_t pll)
{
    if (d == NULL) {
        return -1;
    }
    if (einkdrv__cmd(d, 0x30) != 0 || einkdrv__data(d, pll) != 0) {
        return -1;
    }
    return 0;
}

int einkdrv_set_rearm(einkdrv *d, int enabled)
{
    if (d == NULL) {
        return -1;
    }
    d->rearm = enabled ? 1 : 0;
    return 0;
}

int einkdrv_set_full_interval(einkdrv *d, int interval)
{
    if (d == NULL) {
        return -1;
    }
    d->full_interval = interval;
    return 0;
}
