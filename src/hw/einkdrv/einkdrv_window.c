/* einkdrv_window.c — the windowed and region paths.
 *
 *   display_window()   PTL windowed write (0x90 window, 0x91 partial-in,
 *                      0x92 partial-out). Kept for controllers that support it;
 *                      this UC8253 hung on it (verified 2026-08-11), so nothing
 *                      calls it by default.
 *   clear_region()     white out a rectangle by blending into the baseline and
 *                      running the partial path.
 *
 * Both are baseline-correct: they read last_frame, never invent white, and
 * commit what they actually wrote.
 */

#include "einkdrv_internal.h"

#include <string.h>

int einkdrv_display_window(einkdrv *d, const uint8_t *frame,
                           int x0, int y0, int x1, int y1)
{
    if (d == NULL || frame == NULL) {
        return -1;
    }
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= EPD_WIDTH) x1 = EPD_WIDTH - 1;
    if (y1 >= EPD_HEIGHT) y1 = EPD_HEIGHT - 1;
    if (x1 < x0 || y1 < y0) {
        return -1;
    }

    /* PTL window: HRST/HRED are byte banks (x/8), VRST/VRED are lines,
     * PT_SCAN=0 gates the scan to inside the window only. */
    if (einkdrv__cmd(d, 0x90) != 0) {
        return -1;
    }
    const uint8_t w[7] = {
        (uint8_t)(x0 / 8),
        (uint8_t)(x1 / 8),
        (uint8_t)(y0 & 0xFF),
        (uint8_t)((y0 >> 8) & 0x01),
        (uint8_t)(y1 & 0xFF),
        (uint8_t)((y1 >> 8) & 0x01),
        0x00,
    };
    if (einkdrv__block(d, w, sizeof(w)) != 0) {
        return -1;
    }
    if (einkdrv__cmd(d, 0x91) != 0) { /* partial in */
        return -1;
    }

    const uint8_t *old = d->has_frame ? d->last_frame : einkdrv__zero_frame;
    const int cb = (x1 / 8) - (x0 / 8) + 1; /* bytes per row in the window */
    if (einkdrv__cmd(d, 0x10) != 0) {
        return -1;
    }
    for (int r = y0; r <= y1; ++r) {
        const uint8_t *row = old + (size_t)r * EPD_ROW_BYTES + (size_t)(x0 / 8);
        if (einkdrv__block(d, row, (size_t)cb) != 0) {
            return -1;
        }
    }
    if (einkdrv__cmd(d, 0x13) != 0) {
        return -1;
    }
    for (int r = y0; r <= y1; ++r) {
        const uint8_t *row = frame + (size_t)r * EPD_ROW_BYTES + (size_t)(x0 / 8);
        if (einkdrv__block(d, row, (size_t)cb) != 0) {
            return -1;
        }
    }
    if (einkdrv__refresh(d) != 0) {
        return -1;
    }
    if (einkdrv__cmd(d, 0x92) != 0) { /* partial out */
        return -1;
    }
    einkdrv__commit(d, frame);
    return 0;
}

int einkdrv_clear_region(einkdrv *d, int x0, int y0, int w, int h)
{
    if (d == NULL) {
        return -1;
    }
    if (!d->has_frame) {
        return einkdrv_white_refresh(d); /* no baseline to blend into */
    }
    uint8_t frame[EPD_FRAME_BYTES];
    memcpy(frame, d->last_frame, EPD_FRAME_BYTES);
    for (int y = y0; y < y0 + h && y < EPD_HEIGHT; ++y) {
        if (y < 0) {
            continue;
        }
        for (int x = x0; x < x0 + w && x < EPD_WIDTH; ++x) {
            if (x < 0) {
                continue;
            }
            frame[y * EPD_ROW_BYTES + (x >> 3)] |= (uint8_t)(1u << (7 - (x & 7)));
        }
    }
    return einkdrv_display_partial(d, frame);
}
