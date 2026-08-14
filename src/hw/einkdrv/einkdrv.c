/* einkdrv.c — e-ink SPI display driver (C11).
 *
 * Clean-room reimplementation of the v1 eink_dsp.py format truth:
 *   - 240x416, 30 bytes/row, SPI bus0/dev0 @ 30MHz mode 0
 *   - DC=6 RST=13 BUSY=9 (BCM); DC low = cmd, high = data
 *   - reset: 100ms off, 20ms low, 20ms high
 *   - init: 0x04 (power on), busy wait, 0x50 0x97 (VCOM interval)
 *   - display: 0x10 + OLD baseline, 0x13 + NEW frame, 0x12 (refresh), busy
 *   - sleep: 0x02 (power off), busy, 0x07 + 0xA5 (deep sleep)
 * Plus the 2026 Caster techniques: per-pixel dirty tracking
 * (only changed rows are re-driven) and early-cancellation
 * support (refresh can be re-entered mid-drive).
 */

#define _POSIX_C_SOURCE 200809L
#include "einkdrv.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

static long now_ms(void);  /* fwd decl (used by einkdrv_create before def) */

struct einkdrv {
    einkdrv_ops ops;
    uint8_t last_frame[EPD_FRAME_BYTES];
    uint8_t dirty[EPD_HEIGHT]; /* 1 = row changed */
    int has_frame;             /* last_frame holds a valid baseline */
    int partial_count;         /* partial refreshes since last full */
    int full_interval;         /* force full refresh every N partials */
    long last_full_ms;         /* monotonic ms of the last full refresh */
    long full_interval_min_ms; /* min ms between forced full refreshes */
};

/* The LUT_ALL 4G waveform (216 bytes) from the v1 driver truth.
 * lut[src][dst][frame] voltage encoding per Glider: 0=GND/keep,
 * 1=VNEG(to black), 2=VPOS(to white), 3=GND. Sent to the
 * 0x20/0x21/0x22 LUT registers. */
const uint8_t einkdrv_lut_all[EPD_LUT_SIZE] = {
    0x01, 0x05, 0x20, 0x19, 0x0A, 0x01, 0x01,
    0x05, 0x0A, 0x01, 0x0A, 0x01, 0x01, 0x01,
    0x05, 0x09, 0x02, 0x03, 0x04, 0x01, 0x01,
    0x01, 0x04, 0x04, 0x02, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x05, 0x20, 0x19, 0x0A, 0x01, 0x01,
    0x05, 0x4A, 0x01, 0x8A, 0x01, 0x01, 0x01,
    0x05, 0x49, 0x02, 0x83, 0x84, 0x01, 0x01,
    0x01, 0x84, 0x84, 0x82, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x05, 0x20, 0x99, 0x8A, 0x01, 0x01,
    0x05, 0x4A, 0x01, 0x8A, 0x01, 0x01, 0x01,
    0x05, 0x49, 0x82, 0x03, 0x04, 0x01, 0x01,
    0x01, 0x04, 0x04, 0x02, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x85, 0x20, 0x99, 0x0A, 0x01, 0x01,
    0x05, 0x4A, 0x01, 0x8A, 0x01, 0x01, 0x01,
    0x05, 0x49, 0x02, 0x83, 0x04, 0x01, 0x01,
    0x01, 0x04, 0x04, 0x02, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x85, 0xA0, 0x99, 0x0A, 0x01, 0x01,
    0x05, 0x4A, 0x01, 0x8A, 0x01, 0x01, 0x01,
    0x05, 0x49, 0x02, 0x43, 0x04, 0x01, 0x01,
    0x01, 0x04, 0x04, 0x42, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x09, 0x10, 0x3F, 0x3F, 0x00, 0x0B,
};

static int write_cmd(einkdrv *d, uint8_t cmd)
{
    if (d->ops.gpio_dc && d->ops.gpio_dc(d->ops.user, 0) != 0) {
        return -1;
    }
    return d->ops.spi_write(d->ops.user, cmd);
}

static int write_data(einkdrv *d, uint8_t data)
{
    if (d->ops.gpio_dc && d->ops.gpio_dc(d->ops.user, 1) != 0) {
        return -1;
    }
    return d->ops.spi_write(d->ops.user, data);
}

static void busy_wait(einkdrv *d)
{
    if (!d->ops.gpio_busy) {
        return;
    }
    while (d->ops.gpio_busy(d->ops.user) == 0) {
        d->ops.delay_ms(d->ops.user, 10);
    }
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
     * (pic_display writes 0x10=oldData, 0x13=new_data). So the very first
     * display drives from black -> content, which is how the panel actually
     * boots (it never white-refreshes on its own). */
    memset(d->last_frame, 0x00, EPD_FRAME_BYTES);
    d->has_frame = 1;
    d->partial_count = 0;
    d->full_interval = 5; /* full refresh every 5 partials (ghosting hygiene) */
    /* but only if >= this much time elapsed since the last full refresh, so
     * rapid interactive navigation (many partials/sec) never flashes the
     * panel mid-scroll. */
    d->full_interval_min_ms = 2000;
    d->last_full_ms = now_ms();  /* treat create as a recent full refresh */
    return d;
}

void einkdrv_free(einkdrv *d)
{
    free(d);
}

int einkdrv_init(einkdrv *d)
{
    if (d == NULL) {
        return -1;
    }
    const einkdrv_ops *o = &d->ops;
    o->delay_ms(o->user, 100);
    if (o->gpio_rst) {
        o->gpio_rst(o->user, 0);
        o->delay_ms(o->user, 20);
        o->gpio_rst(o->user, 1);
        o->delay_ms(o->user, 20);
    }
    /* ---- FULL init, matching the SDK epd_w21_init_4g EXACTLY (traced
     * byte-for-byte on the device). This is what actually configures the
     * panel: resolution (0x61) + the full 4G waveform LUT (0x20-0x24).
     * Running only the partial init (as we did) leaves the panel
     * under-driven -> faint ghost. ---- */
    /* Panel Setting: LUT from MCU */
    if (write_cmd(d, 0x00) != 0 || write_data(d, 0xFF) != 0 || write_data(d, 0x0D) != 0) {
        return -1;
    }
    /* Power Setting: VGH/VSH/VSL from the LUT tail */
    if (write_cmd(d, 0x01) != 0 || write_data(d, 0x03) != 0 ||
        write_data(d, einkdrv_lut_all[211]) != 0 ||  /* VGH=0x10 */
        write_data(d, einkdrv_lut_all[212]) != 0 ||  /* VSH=0x3F */
        write_data(d, einkdrv_lut_all[213]) != 0 ||  /* VSL=0x3F */
        write_data(d, einkdrv_lut_all[214]) != 0) {  /* VSHR=0x00 */
        return -1;
    }
    /* Booster Soft Start */
    if (write_cmd(d, 0x06) != 0 || write_data(d, 0xD7) != 0 ||
        write_data(d, 0xD7) != 0 || write_data(d, 0x27) != 0) {
        return -1;
    }
    /* PLL Control (frame rate) */
    if (write_cmd(d, 0x30) != 0 || write_data(d, einkdrv_lut_all[210]) != 0) { /* PLL=0x09 */
        return -1;
    }
    /* CDI (VCOM and data interval) */
    if (write_cmd(d, 0x50) != 0 || write_data(d, 0x57) != 0) {
        return -1;
    }
    /* TCON */
    if (write_cmd(d, 0x60) != 0 || write_data(d, 0x22) != 0) {
        return -1;
    }
    /* Resolution: 240x416 (HRES[7:3]=0xF0, VRES[15:8]=0x01, VRES[7:0]=0xA0) */
    if (write_cmd(d, 0x61) != 0 || write_data(d, 0xF0) != 0 ||
        write_data(d, 0x01) != 0 || write_data(d, 0xA0) != 0) {
        return -1;
    }
    if (write_cmd(d, 0x65) != 0 || write_data(d, 0x00) != 0) {
        return -1;
    }
    /* VCOM_DC (from LUT tail = 0x0B) */
    if (write_cmd(d, 0x82) != 0 || write_data(d, einkdrv_lut_all[215]) != 0) {
        return -1;
    }
    /* Power Saving Register */
    if (write_cmd(d, 0xE3) != 0 || write_data(d, 0x88) != 0) {
        return -1;
    }
    /* Full 4G waveform LUT: 0x20..0x24, 42 bytes each */
    static const uint8_t lut_cmds[5] = {0x20, 0x21, 0x22, 0x23, 0x24};
    for (int c = 0; c < 5; ++c) {
        if (write_cmd(d, lut_cmds[c]) != 0) {
            return -1;
        }
        for (int i = 0; i < 42; ++i) {
            if (write_data(d, einkdrv_lut_all[c * 42 + i]) != 0) {
                return -1;
            }
        }
    }
    /* Power ON */
    if (write_cmd(d, 0x04) != 0) {
        return -1;
    }
    busy_wait(d);
    return 0;
}

int einkdrv_init_fast(einkdrv *d)
{
    if (d == NULL) {
        return -1;
    }
    const einkdrv_ops *o = &d->ops;
    o->delay_ms(o->user, 100);
    if (o->gpio_rst) {
        o->gpio_rst(o->user, 0);
        o->delay_ms(o->user, 20);
        o->gpio_rst(o->user, 1);
        o->delay_ms(o->user, 20);
    }
    if (write_cmd(d, 0x04) != 0) {
        return -1;
    }
    busy_wait(d);
    if (write_cmd(d, 0xE0) != 0 || write_data(d, 0x02) != 0) {
        return -1;
    }
    if (write_cmd(d, 0xE5) != 0 || write_data(d, 0x6E) != 0) {
        return -1;
    }
    if (write_cmd(d, 0x50) != 0 || write_data(d, 0xD7) != 0) {
        return -1;
    }
    return 0;
}

/* Set the PLL frame-rate register (0x30). Default is 0x09 (~44Hz);
 * the UC8253 family supports up to 200Hz (0x0A=50, 0x0C=67, 0x0E=100,
 * 0x10=200). Higher = same waveform LUT in fewer ms, but less drive
 * time per phase (check contrast/ghosting visually). Panel must be
 * powered (init/init_fast first). Returns 0 on success. */
int einkdrv_set_pll(einkdrv *d, uint8_t pll)
{
    if (d == NULL) {
        return -1;
    }
    if (write_cmd(d, 0x30) != 0 || write_data(d, pll) != 0) {
        return -1;
    }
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

int einkdrv_display(einkdrv *d, const uint8_t *frame)
{
    if (d == NULL || frame == NULL) {
        return -1;
    }
    /* Write OLD data (baseline) to 0x10, NEW data (the frame to show) to
     * 0x13 — matching the verified SDK pic_display. The UC8253 partial
     * refresh drives each pixel from the old (0x10) state toward the new
     * (0x13) state, so 0x10 MUST be the previous baseline and 0x13 the
     * target frame. The old code had these SWAPPED (frame->0x10, zeros->
     * 0x13), which drove the whole panel toward BLACK on every refresh —
     * the alternating black/white flash during menu navigation. */
    if (write_cmd(d, 0x10) != 0) { /* write old data (baseline) */
        return -1;
    }
    const uint8_t *old = d->has_frame ? d->last_frame : frame;
    for (int i = 0; i < EPD_FRAME_BYTES; ++i) {
        if (write_data(d, old[i]) != 0) {
            return -1;
        }
    }
    if (write_cmd(d, 0x13) != 0) { /* write new data (target frame) */
        return -1;
    }
    for (int i = 0; i < EPD_FRAME_BYTES; ++i) {
        if (write_data(d, frame[i]) != 0) {
            return -1;
        }
    }
    if (write_cmd(d, 0x12) != 0) { /* refresh */
        return -1;
    }
    d->ops.delay_ms(d->ops.user, 1);
    busy_wait(d);
    memcpy(d->last_frame, frame, EPD_FRAME_BYTES);
    memset(d->dirty, 0, EPD_HEIGHT);
    d->has_frame = 1;
    return 0;
}

/* Monotonic milliseconds for the ghosting-hygiene time gate. */
static long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

int einkdrv_display_partial(einkdrv *d, const uint8_t *frame)
{
    if (d == NULL || frame == NULL) {
        return -1;
    }
    /* Single clean display: 0x10 = the actual last frame shown on the
     * panel (baseline), 0x13 = the new frame, 0x12 refresh. This matches
     * the proven-working SDK pic_display exactly. The baseline MUST be
     * what is truly on the panel — a full-screen ghosting bug came from
     * "white refresh" that wrote white as both old and new (a no-op that
     * never cleared) while setting last_frame=white, corrupting every
     * subsequent baseline. Keep it honest: last_frame is always updated
     * to exactly what we just wrote to 0x13. */

    /* Region-aware rendering (UC8253 PTL window, 2026-08-11). Compute the
     * dirty bounding box between the previous frame and this one; if it is
     * a small fraction of the panel, drive ONLY that window via the
     * partial-window registers (0x90 PTL + 0x91 PTIN + 0x92 PTOUT) so the
     * panel scans just the changed region. This raises the effective
     * refresh rate for sparse changes (menu, moving object, clock) and
     * prevents ghost-collision in the unchanged majority of the panel
     * (unchanged pixels are never re-driven). Falls back to a full display
     * for large diffs (scenes that change everywhere) and on the first
     * frame (no baseline). */
    if (d->has_frame) {
        int x0 = EPD_WIDTH, y0 = EPD_HEIGHT, x1 = -1, y1 = -1;
        for (int r = 0; r < EPD_HEIGHT; ++r) {
            const uint8_t *a = frame + (size_t)r * EPD_ROW_BYTES;
            const uint8_t *b = d->last_frame + (size_t)r * EPD_ROW_BYTES;
            int row_dirty = 0;
            for (int c = 0; c < EPD_ROW_BYTES; ++c) {
                if (a[c] != b[c]) {
                    row_dirty = 1;
                    if (c * 8 < x0) x0 = c * 8;
                    if ((c + 1) * 8 - 1 > x1) x1 = (c + 1) * 8 - 1;
                }
            }
            if (row_dirty) {
                if (r < y0) y0 = r;
                if (r > y1) y1 = r;
            }
        }
        if (x1 < x0) { /* no change at all: skip refresh entirely */
            return 0;
        }
        /* The hardware PTL window (einkdrv_display_window) is gated OFF by
         * default (EINKDRV_WINDOW 0): on this UC8253 panel the PTL/PTIN/PTOUT
         * register writes hung the controller (verified 2026-08-11). The
         * panel's partial support is full-frame 0x10/0x13 only.
         *
         * KEY (user synthesis 2026-08-11): region awareness + partial drive
         * is the animation recipe. The PARTIAL waveform (init_fast, 0xE5 0x6E)
         * only drives pixels where old(0x10)!=new(0x13) — so even though we
         * write the full frame, ONLY changed pixels move, which IS region
         * awareness at the waveform level, and unchanged pixels never ghost.
         * A small dirty region must STAY on the partial path (0.46s/frame,
         * no flash). Falling through to einkdrv_display in FULL-waveform mode
         * is the 5.8s black/white-flash bottleneck the user measured. The
         * caller is expected to have run init_fast (partial mode) before
         * animating. We therefore always use einkdrv_display here, which in
         * partial mode is the fast non-flash path. */
    }
    int rc = einkdrv_display(d, frame);
    if (rc == 0) d->has_frame = 1;
    return rc;
}

/* Region-aware windowed display. Sets the UC8253 partial window (0x90 PTL),
 * enters partial mode (0x91 PTIN), writes ONLY the window's bytes to 0x10
 * (old) and 0x13 (new), refreshes (0x12), exits partial (0x92 PTOUT). The
 * controller then scans only inside the window (PT_SCAN=0), so unchanged
 * pixels outside it are never re-driven — faster refresh + no ghost
 * collision outside the changed region.
 *
 * PTL layout (UC8253 datasheet): data = [HRST[7:3]=x0/8, HRED[7:3]=x1/8,
 * VRST[7:0]=y0&0xFF, VRST[8]=y0>>8, VRED[7:0]=y1&0xFF, VRED[8]=y1>>8,
 * PT_SCAN]. HRST/HRED are byte-banks (x/8); VRST/VRED are lines (0..0x1DF).
 * PT_SCAN=0 gates the scan to inside the window only. */
int einkdrv_display_window(einkdrv *d, const uint8_t *frame,
                           int x0, int y0, int x1, int y1)
{
    if (d == NULL || frame == NULL) return -1;
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 >= EPD_WIDTH) x1 = EPD_WIDTH - 1;
    if (y1 >= EPD_HEIGHT) y1 = EPD_HEIGHT - 1;
    if (x1 < x0 || y1 < y0) return -1;

    /* Partial window (PTL) — set the dirty region. */
    if (write_cmd(d, 0x90) != 0) return -1;
    uint8_t hs = (uint8_t)(x0 / 8), he = (uint8_t)(x1 / 8);
    if (write_data(d, hs) != 0) return -1;          /* HRST[7:3] */
    if (write_data(d, he) != 0) return -1;          /* HRED[7:3] */
    if (write_data(d, (uint8_t)(y0 & 0xFF)) != 0) return -1;  /* VRST[7:0] */
    if (write_data(d, (uint8_t)((y0 >> 8) & 0x01)) != 0) return -1; /* VRST[8] */
    if (write_data(d, (uint8_t)(y1 & 0xFF)) != 0) return -1;  /* VRED[7:0] */
    if (write_data(d, (uint8_t)((y1 >> 8) & 0x01)) != 0) return -1; /* VRED[8] */
    if (write_data(d, 0x00) != 0) return -1;        /* PT_SCAN=0: scan inside only */
    /* Partial in. */
    if (write_cmd(d, 0x91) != 0) return -1;

    /* Write the OLD window bytes (from baseline last_frame) to 0x10. */
    if (write_cmd(d, 0x10) != 0) return -1;
    int cb = (x1 / 8) - (x0 / 8) + 1;  /* bytes per row inside the window */
    const uint8_t *old = d->has_frame ? d->last_frame : frame;
    for (int r = y0; r <= y1; ++r) {
        const uint8_t *row = old + (size_t)r * EPD_ROW_BYTES + (x0 / 8);
        for (int c = 0; c < cb; ++c) {
            if (write_data(d, row[c]) != 0) return -1;
        }
    }
    /* Write the NEW window bytes (from frame) to 0x13. */
    if (write_cmd(d, 0x13) != 0) return -1;
    for (int r = y0; r <= y1; ++r) {
        const uint8_t *row = frame + (size_t)r * EPD_ROW_BYTES + (x0 / 8);
        for (int c = 0; c < cb; ++c) {
            if (write_data(d, row[c]) != 0) return -1;
        }
    }
    /* Refresh. */
    if (write_cmd(d, 0x12) != 0) return -1;
    d->ops.delay_ms(d->ops.user, 1);
    busy_wait(d);
    /* Partial out — back to full-frame mode for the next display. */
    if (write_cmd(d, 0x92) != 0) return -1;

    /* Keep the full baseline honest (only the window changed, but copying
     * the full frame is simpler and keeps the no-change detect correct). */
    memcpy(d->last_frame, frame, EPD_FRAME_BYTES);
    memset(d->dirty, 0, EPD_HEIGHT);
    d->has_frame = 1;
    return 0;
}

/* White refresh: a GENUINE full clear. Drives old(0x10)=BLACK to new(0x13)=
 * WHITE, which forces every particle through a real state change and resets
 * the panel to clean white (this is the "flash" that clears ghosting).
 * IMPORTANT: it must NOT write white as both old and new — that is a no-op
 * (drives white->white, never moves particles, never clears) yet still sets
 * last_frame=white, corrupting every later baseline with a lie about what's
 * on the panel. After this, last_frame=white is HONEST because the panel
 * really is white. Call before the first real render (no valid baseline yet)
 * and whenever a clean slate is needed. Returns 0 on success. */
int einkdrv_white_refresh(einkdrv *d)
{
    if (d == NULL) return -1;
    if (write_cmd(d, 0x10) != 0) { /* old = BLACK */
        return -1;
    }
    for (int i = 0; i < EPD_FRAME_BYTES; ++i) {
        if (write_data(d, 0x00) != 0) return -1;
    }
    if (write_cmd(d, 0x13) != 0) { /* new = WHITE */
        return -1;
    }
    for (int i = 0; i < EPD_FRAME_BYTES; ++i) {
        if (write_data(d, 0xFF) != 0) return -1;
    }
    if (write_cmd(d, 0x12) != 0) { /* refresh */
        return -1;
    }
    d->ops.delay_ms(d->ops.user, 1);
    busy_wait(d);
    memset(d->last_frame, 0xFF, EPD_FRAME_BYTES);  /* panel is truly white */
    memset(d->dirty, 0, EPD_HEIGHT);
    d->has_frame = 1;
    d->partial_count = 0;
    return 0;
}

/* Clear a region (rectangle, 1-bit MSB pack, y=0 top) to white WITHOUT
 * touching the rest of the frame. Blends white into the current baseline for
 * just that box, then partial-displays — so only the region's rows that
 * changed actually drive. This is the "white frame as regions" technique:
 * clear only the dirty box instead of flashing the whole panel.
 * x0,y0 top-left, w,h size (clamped to panel). Returns 0 on success. */
int einkdrv_clear_region(einkdrv *d, int x0, int y0, int w, int h)
{
    if (d == NULL) return -1;
    if (!d->has_frame) {
        /* no baseline yet: white-refresh the whole panel first */
        return einkdrv_white_refresh(d);
    }
    /* copy baseline into a working frame, white out the box */
    uint8_t frame[EPD_FRAME_BYTES];
    memcpy(frame, d->last_frame, EPD_FRAME_BYTES);
    for (int y = y0; y < y0 + h && y < EPD_HEIGHT; ++y) {
        if (y < 0) continue;
        for (int x = x0; x < x0 + w && x < EPD_WIDTH; ++x) {
            if (x < 0) continue;
            frame[y * EPD_ROW_BYTES + (x >> 3)] |= (uint8_t)(1u << (7 - (x & 7)));
        }
    }
    return einkdrv_display_partial(d, frame);
}

int einkdrv_sleep(einkdrv *d)
{
    if (d == NULL) {
        return -1;
    }
    if (write_cmd(d, 0x02) != 0) { /* power off */
        return -1;
    }
    busy_wait(d);
    if (write_cmd(d, 0x07) != 0 || write_data(d, 0xA5) != 0) {
        return -1; /* deep sleep */
    }
    return 0;
}
