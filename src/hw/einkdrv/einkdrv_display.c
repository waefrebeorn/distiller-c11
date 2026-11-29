/* einkdrv_display.c — the whole-frame paths: full write and partial write.
 *
 *   display()          full RAM write (0x10 baseline, 0x13 frame, 0x12).
 *   display_partial()  same wire format, skipped entirely when the frame is
 *                      identical; PTL windowing stays OFF (0x90/0x91/0x92 hung
 *                      this UC8253 - verified 2026-08-11).
 *
 * Invariant: last_frame is exactly what was written to 0x13. A "white refresh"
 * that writes white to both 0x10 and 0x13 is a no-op that never clears yet
 * claims the panel is white - that lie corrupts every later baseline (it
 * produced a full-screen ghost bug).
 *
 * Window and region ops live in einkdrv_window.c; the waveform-switching
 * policies (white refresh, quality redraw) in einkdrv_refresh.c.
 */

#include "einkdrv_internal.h"

#include <string.h>

#include "einkdrv_baseline.h"

/* New baseline: the frame just sent is now what the glass holds, and the
 * dirty map resets because there is nothing left to re-drive. */
void einkdrv__commit(einkdrv *d, const uint8_t *frame)
{
    if (frame != NULL) {
        memcpy(d->last_frame, frame, EPD_FRAME_BYTES);
    }
    memset(d->dirty, 0, EPD_HEIGHT);
    d->has_frame = 1;
    d->baseline_known = 1;
    /* Remember it for the next process: the panel keeps this page while we are
     * gone, so a later session can drive from it instead of slating. */
    einkdrv_baseline_save(d->last_frame, EPD_FRAME_BYTES);
}



/* All-black reference, shared by every path that has no baseline yet. v1's
 * pic_display starts from oldData = [0]*12480: the UC8253 drives each pixel
 * from the 0x10 state toward the 0x13 state, so black is the true start. */
const uint8_t einkdrv__zero_frame[EPD_FRAME_BYTES]; /* BSS, all zero */

int einkdrv__dirty_box(const uint8_t *a, const uint8_t *b,
                       int *x0, int *y0, int *x1, int *y1)
{
    int bx0 = EPD_WIDTH, by0 = EPD_HEIGHT, bx1 = -1, by1 = -1;
    for (int r = 0; r < EPD_HEIGHT; ++r) {
        const uint8_t *ra = a + (size_t)r * EPD_ROW_BYTES;
        const uint8_t *rb = b + (size_t)r * EPD_ROW_BYTES;
        int row_dirty = 0;
        for (int c = 0; c < EPD_ROW_BYTES; ++c) {
            if (ra[c] != rb[c]) {
                row_dirty = 1;
                if (c * 8 < bx0) {
                    bx0 = c * 8;
                }
                if ((c + 1) * 8 - 1 > bx1) {
                    bx1 = (c + 1) * 8 - 1;
                }
            }
        }
        if (row_dirty) {
            if (r < by0) {
                by0 = r;
            }
            if (r > by1) {
                by1 = r;
            }
        }
    }
    if (x0 != NULL) *x0 = bx0;
    if (y0 != NULL) *y0 = by0;
    if (x1 != NULL) *x1 = bx1;
    if (y1 != NULL) *y1 = by1;
    return (bx1 < bx0) ? 0 : 1; /* 0 = identical frames */
}

int einkdrv_display(einkdrv *d, const uint8_t *frame)
{
    if (d == NULL || frame == NULL) {
        return -1;
    }
    /* 0x10 = OLD (baseline), 0x13 = NEW (this frame), 0x12 = refresh. The
     * UC8253 drives each pixel from the 0x10 state toward the 0x13 state, so
     * the baseline must be what is actually on the glass. Swapping these (the
     * original bug) drove the whole panel toward black on every refresh — the
     * alternating black/white flash during menu navigation.
     *
     * First frame: baseline is ALL BLACK, not the frame itself. v1's
     * pic_display does oldData = [0]*12480. A self-baseline says "nothing
     * changed", so the refresh barely drives and the page lands mid-grey
     * (measured band/page 0.80 vs 0.35 with the black baseline). */
    const uint8_t *old = d->has_frame ? d->last_frame : einkdrv__zero_frame;
    if (einkdrv__cmd(d, 0x10) != 0 || einkdrv__block(d, old, EPD_FRAME_BYTES) != 0) {
        return -1;
    }
    if (einkdrv__cmd(d, 0x13) != 0 || einkdrv__block(d, frame, EPD_FRAME_BYTES) != 0) {
        return -1;
    }
    if (einkdrv__refresh(d) != 0) {
        return -1;
    }
    einkdrv__commit(d, frame);
    return 0;
}

int einkdrv_display_partial(einkdrv *d, const uint8_t *frame)
{
    if (d == NULL || frame == NULL) {
        return -1;
    }
    if (d->has_frame) {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        if (einkdrv__dirty_box(frame, d->last_frame, &x0, &y0, &x1, &y1) == 0) {
            return 0; /* nothing changed: no refresh at all (0 ms frame) */
        }
        /* Region awareness at THIS panel is the waveform, not the window: the
         * partial waveform only moves pixels where old != new, so writing the
         * full frame already leaves unchanged pixels untouched. The PTL window
         * registers (0x90/0x91/0x92) hung this controller, so they stay off
         * (EINKDRV_WINDOW=0, verified 2026-08-11). Falling through to a full
         * 4G display here is the 5.8 s flash bottleneck — the caller must have
         * run init_fast, which is what makes display() the fast no-flash path. */
        (void)x0;
        (void)y0;
        (void)x1;
        (void)y1;
    }
    /* A one-pass partial drive on this UC8253 does not fully re-drive the
     * waveform state; the next frame inherits residue. Re-arming first is what
     * makes each frame land clean (measured: 612 ms with, 430 ms without, and
     * without it 8 menu moves leave 4 ghost bands). */
    if (d->rearm && einkdrv_init_fast(d) != 0) {
        return -1;
    }
    return einkdrv_display(d, frame);
}
