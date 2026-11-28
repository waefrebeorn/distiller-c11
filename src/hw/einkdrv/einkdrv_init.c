/* einkdrv_init.c — reset, full init, partial init, boot, deep sleep.
 *
 * The session phases. The register programme itself is einkdrv_setup.c; this file
 * decides which of them run and in what order, which is the part with the two
 * measured rules:
 *
 *   einkdrv_init()       full: the 4G LUT goes in. High contrast, ~5.8 s per
 *                        later refresh (the 4G scan). Boot, and the slate.
 *   einkdrv_init_fast()  partial: power + 0xE0/0xE5/0x50 partial flags, no LUT
 *                        load. The interactive path (~0.43 s), same as v1's
 *                        epd_init_part -> pic_display.
 *
 * A cold panel that only ever gets the partial init stays under-driven, and
 * 1-bit content painted from a black baseline on the 4G LUT stops at white ~50
 * instead of ~76. Those two failures are why both phases exist and why boot()
 * orders them the way it does.
 */

#define _POSIX_C_SOURCE 200809L
#include "einkdrv_internal.h"

int einkdrv__reset(einkdrv *d)
{
    const einkdrv_ops *o = &d->ops;
    o->delay_ms(o->user, 100);
    if (o->gpio_rst != NULL) {
        o->gpio_rst(o->user, 0);
        o->delay_ms(o->user, 20);
        o->gpio_rst(o->user, 1);
        o->delay_ms(o->user, 20);
    }
    return 0;
}

int einkdrv_init(einkdrv *d)
{
    if (d == NULL) {
        return -1;
    }
    if (einkdrv__reset(d) != 0) {
        return -1;
    }
    return einkdrv__panel_setup(d);
}

int einkdrv_init_fast(einkdrv *d)
{
    if (d == NULL) {
        return -1;
    }
    if (einkdrv__reset(d) != 0) {
        return -1;
    }
    if (einkdrv__cmd(d, 0x04) != 0) { /* power on */
        return -1;
    }
    einkdrv__busy_wait(d);
    /* The v1 epd_init_part truth: 0xE5 0x6E (NOT 0x5A) and 0x50 0xD7. */
    if (einkdrv__cmd(d, 0xE0) != 0 || einkdrv__data(d, 0x02) != 0) {
        return -1;
    }
    if (einkdrv__cmd(d, 0xE5) != 0 || einkdrv__data(d, 0x6E) != 0) {
        return -1;
    }
    if (einkdrv__cmd(d, 0x50) != 0 || einkdrv__data(d, 0xD7) != 0) {
        return -1;
    }
    d->partial_mode = 1;
    return 0;
}

/* Session bring-up: clean slate, then the fast waveform.
 *
 * The order matters and is the whole point. The full init loads the 4G LUT —
 * without it a cold panel is under-driven (grey page). The white refresh gives
 * a genuine clean slate while the 4G LUT is active, which is the only place a
 * full-panel flash belongs. Then init_fast switches to the partial waveform, so
 * every later display() is ~0.43 s instead of ~5.7 s.
 *
 * Measured on the v1 panel: init_fast -> display 429 ms, init (4G) -> display
 * 5742 ms, init_fast again -> 430 ms. A white_refresh() in the middle of a
 * partial-mode session is what used to drag the controller back into the long
 * scan (and made navigation look like it lost the last frame). */
int einkdrv_boot(einkdrv *d)
{
    if (d == NULL) {
        return -1;
    }
    if (einkdrv_init(d) != 0) {
        return -1;
    }
    if (einkdrv_white_refresh(d) != 0) {
        return -1;
    }
    return einkdrv_init_fast(d);
}

int einkdrv_sleep(einkdrv *d)
{
    if (d == NULL) {
        return -1;
    }
    if (einkdrv__cmd(d, 0x02) != 0) { /* power off */
        return -1;
    }
    einkdrv__busy_wait(d);
    if (einkdrv__cmd(d, 0x07) != 0 || einkdrv__data(d, 0xA5) != 0) {
        return -1; /* deep sleep */
    }
    return 0;
}
