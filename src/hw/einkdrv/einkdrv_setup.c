/* einkdrv_setup.c — the panel's cold register programme (v1 init_4g, byte for byte).
 *
 * This is the only place in the driver that writes the controller's static
 * configuration: panel setting, booster, PLL, CDI, TCON, resolution, VCOM_DC,
 * then the 4G waveform itself. It is a data sheet sequence, not logic, so it is
 * kept apart from the session phases in einkdrv_init.c that order resets, power
 * and waveform switches.
 *
 * Verified against v1's epd_w21_init_4g by recording the (DC, byte) stream:
 * tools/drv_stream prints a hash of everything the driver puts on the wire, and
 * these register writes must not change it.
 */

#include "einkdrv_internal.h"

int einkdrv__panel_setup(einkdrv *d)
{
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
