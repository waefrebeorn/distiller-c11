/* einkdrv_display.c — the four ways a frame reaches the glass.
 *
 *   display()          full RAM write (0x10 baseline, 0x13 frame, 0x12).
 *   display_partial()  same wire format, but skips the whole refresh when the
 *                      frame is identical; PTL windowing stays OFF (0x90/0x91/
 *                      0x92 hung this UC8253 — verified 2026-08-11).
 *   display_window()   the PTL windowed path, kept for hardware that supports
 *                      it. Not called by default.
 *   white_refresh()    genuine black->white drive, resets the baseline.
 *   clear_region()     white out a rectangle via the baseline.
 *
 * Invariant for every path: last_frame is exactly what was written to 0x13.
 * A "white refresh" that writes white to both 0x10 and 0x13 is a no-op that
 * never clears yet claims the panel is white — that lie corrupts every later
 * baseline (it produced a full-screen ghost bug).
 */

#include "einkdrv_internal.h"

#include <string.h>

static const uint8_t ZERO_FRAME[EPD_FRAME_BYTES]; /* all black, BSS */
static const uint8_t WHITE_FRAME_BYTE = 0xFF;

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
    const uint8_t *old = d->has_frame ? d->last_frame : ZERO_FRAME;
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

    const uint8_t *old = d->has_frame ? d->last_frame : ZERO_FRAME;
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

int einkdrv_white_refresh(einkdrv *d)
{
    if (d == NULL) {
        return -1;
    }
    /* A white refresh is a full-panel transition: it belongs on the 4G
     * waveform. Doing it while the partial waveform is loaded drags the
     * controller into the ~5.7 s scan for every later frame (measured), so
     * switch to the full LUT first and back to partial afterwards. */
    const int was_partial = d->partial_mode;
    if (was_partial && einkdrv_init(d) != 0) {
        return -1;
    }
    /* Drive old=BLACK to new=WHITE: every particle crosses a real state
     * change, so the panel really is clean white afterwards and last_frame=
     * white is then the truth. */
    uint8_t white[EPD_FRAME_BYTES];
    memset(white, WHITE_FRAME_BYTE, sizeof(white));
    if (einkdrv__cmd(d, 0x10) != 0 || einkdrv__block(d, ZERO_FRAME, EPD_FRAME_BYTES) != 0) {
        return -1;
    }
    if (einkdrv__cmd(d, 0x13) != 0 || einkdrv__block(d, white, EPD_FRAME_BYTES) != 0) {
        return -1;
    }
    if (einkdrv__refresh(d) != 0) {
        return -1;
    }
    einkdrv__commit(d, white);
    d->partial_count = 0;
    if (was_partial && einkdrv_init_fast(d) != 0) {
        return -1; /* partial mode is what the session expects */
    }
    return 0;
}

int einkdrv_refresh_quality(einkdrv *d, const uint8_t *frame)
{
    if (d == NULL || frame == NULL) {
        return -1;
    }
    /* 4G first: the long scan is what actually reaches full black and full
     * white, so this is where contrast comes back from. */
    if (einkdrv_init(d) != 0) {
        return -1;
    }
    if (einkdrv_display(d, frame) != 0) {
        return -1;
    }
    /* Back to the interactive waveform, or the next frames cost 5.7 s. */
    return einkdrv_init_fast(d);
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
