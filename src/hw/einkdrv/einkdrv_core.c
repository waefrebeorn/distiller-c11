/* einkdrv_core.c — driver context, SPI transport primitives, timing.
 *
 * The only TU that touches d->ops directly for byte-level I/O: every other
 * file calls einkdrv__cmd/data/block/refresh. That keeps the "DC low = cmd,
 * DC high = data" rule in exactly one place.
 */

#define _POSIX_C_SOURCE 200809L
#include "einkdrv_internal.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

int einkdrv__cmd(einkdrv *d, uint8_t cmd)
{
    if (d->ops.gpio_dc != NULL && d->ops.gpio_dc(d->ops.user, 0) != 0) {
        return -1;
    }
    return d->ops.spi_write(d->ops.user, cmd);
}

int einkdrv__data(einkdrv *d, uint8_t data)
{
    if (d->ops.gpio_dc != NULL && d->ops.gpio_dc(d->ops.user, 1) != 0) {
        return -1;
    }
    return d->ops.spi_write(d->ops.user, data);
}

int einkdrv__block(einkdrv *d, const uint8_t *buf, size_t n)
{
    if (buf == NULL) {
        return -1;
    }
    if (d->ops.gpio_dc != NULL && d->ops.gpio_dc(d->ops.user, 1) != 0) {
        return -1;
    }
    for (size_t i = 0; i < n; ++i) {
        if (d->ops.spi_write(d->ops.user, buf[i]) != 0) {
            return -1;
        }
    }
    return 0;
}

void einkdrv__busy_wait(einkdrv *d)
{
    if (d->ops.gpio_busy == NULL) {
        return;
    }
    while (d->ops.gpio_busy(d->ops.user) == 0) {
        d->ops.delay_ms(d->ops.user, 10);
    }
}

long einkdrv__now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

int einkdrv__refresh(einkdrv *d)
{
    if (einkdrv__cmd(d, 0x12) != 0) {
        return -1;
    }
    d->ops.delay_ms(d->ops.user, 1); /* settle delay the SDK uses */
    einkdrv__busy_wait(d);
    return 0;
}

void einkdrv__commit(einkdrv *d, const uint8_t *frame)
{
    if (frame != NULL) {
        memcpy(d->last_frame, frame, EPD_FRAME_BYTES);
    }
    memset(d->dirty, 0, EPD_HEIGHT);
    d->has_frame = 1;
}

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
    d->last_full_ms = einkdrv__now_ms(); /* create counts as a recent full */
    return d;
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
