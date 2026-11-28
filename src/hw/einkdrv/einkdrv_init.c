/* einkdrv_init.c — reset, full init, partial init, deep sleep.
 *
 * Two inits exist because the panel has two personalities:
 *   einkdrv_init()       full: resolution + the 4G LUT + power. High contrast,
 *                        ~5.8 s per later refresh (the 4G scan). Boot only.
 *   einkdrv_init_fast()  partial: power + 0xE0/0xE5/0x50 partial-mode flags,
 *                        no LUT load. This is the interactive/animation path
 *                        v1 uses (epd_init_part -> pic_display).
 * Calling only the partial init on a cold panel leaves it under-driven, which
 * is why the very first draw of a session wants the full init.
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
    /* Byte-for-byte match of the SDK's epd_w21_init_4g, traced on the device.
     * Panel Setting: LUT from MCU. */
    if (einkdrv__cmd(d, 0x00) != 0 || einkdrv__data(d, 0xFF) != 0 ||
        einkdrv__data(d, 0x0D) != 0) {
        return -1;
    }
    /* Power Setting: VGH/VSH/VSL/VSHR from the LUT tail. */
    if (einkdrv__cmd(d, 0x01) != 0 || einkdrv__data(d, 0x03) != 0 ||
        einkdrv__data(d, einkdrv_lut_all[211]) != 0 || /* VGH  = 0x10 */
        einkdrv__data(d, einkdrv_lut_all[212]) != 0 || /* VSH  = 0x3F */
        einkdrv__data(d, einkdrv_lut_all[213]) != 0 || /* VSL  = 0x3F */
        einkdrv__data(d, einkdrv_lut_all[214]) != 0) { /* VSHR = 0x00 */
        return -1;
    }
    /* Booster Soft Start. */
    if (einkdrv__cmd(d, 0x06) != 0 || einkdrv__data(d, 0xD7) != 0 ||
        einkdrv__data(d, 0xD7) != 0 || einkdrv__data(d, 0x27) != 0) {
        return -1;
    }
    /* PLL Control (frame rate) — 0x09 (~44 Hz). */
    if (einkdrv__cmd(d, 0x30) != 0 || einkdrv__data(d, einkdrv_lut_all[210]) != 0) {
        return -1;
    }
    /* CDI (VCOM and data interval). */
    if (einkdrv__cmd(d, 0x50) != 0 || einkdrv__data(d, 0x57) != 0) {
        return -1;
    }
    /* TCON. */
    if (einkdrv__cmd(d, 0x60) != 0 || einkdrv__data(d, 0x22) != 0) {
        return -1;
    }
    /* Resolution 240x416: HRES[7:3]=0xF0, VRES[15:8]=0x01, VRES[7:0]=0xA0. */
    if (einkdrv__cmd(d, 0x61) != 0 || einkdrv__data(d, 0xF0) != 0 ||
        einkdrv__data(d, 0x01) != 0 || einkdrv__data(d, 0xA0) != 0) {
        return -1;
    }
    if (einkdrv__cmd(d, 0x65) != 0 || einkdrv__data(d, 0x00) != 0) {
        return -1;
    }
    /* VCOM_DC from the LUT tail (0x0B). */
    if (einkdrv__cmd(d, 0x82) != 0 || einkdrv__data(d, einkdrv_lut_all[215]) != 0) {
        return -1;
    }
    /* Power-saving register. */
    if (einkdrv__cmd(d, 0xE3) != 0 || einkdrv__data(d, 0x88) != 0) {
        return -1;
    }
    /* The 4G waveform. */
    if (einkdrv__write_lut(d) != 0) {
        return -1;
    }
    /* Power ON. */
    if (einkdrv__cmd(d, 0x04) != 0) {
        return -1;
    }
    einkdrv__busy_wait(d);
    d->partial_mode = 0; /* the 4G LUT is loaded: ~5.7 s scans until switched */
    return 0;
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
