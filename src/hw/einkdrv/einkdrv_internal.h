#ifndef EINKDRV_INTERNAL_H
#define EINKDRV_INTERNAL_H

/* einkdrv_internal.h — private to src/hw/einkdrv/. NOT a public header.
 *
 * Holds the driver context behind the opaque `einkdrv` plus the transport
 * primitives every refresh path shares, so no TU re-implements the SPI loop
 * or the busy wait. Nothing outside this directory may include it; consumers
 * see einkdrv.h (public API) or einkdrv_pi.h (device transport) only.
 *
 * File map:
 *   einkdrv_core.c      lifecycle, transport primitives, timing, refresh/commit
 *   einkdrv_waveform.c  the 216-byte 4G LUT + its five register writes
 *   einkdrv_init.c      reset, full init, partial init, deep sleep
 *   einkdrv_display.c   display, display_partial, display_window, white/clear
 *   einkdrv_pi.c        CM4/CM5 transport (spidev + gpiochip) + ctypes ABI
 */

#include <stddef.h>
#include <stdint.h>

#include "einkdrv.h"

struct einkdrv {
    einkdrv_ops ops;
    uint8_t last_frame[EPD_FRAME_BYTES];
    uint8_t dirty[EPD_HEIGHT]; /* 1 = row changed (reserved: window gating) */
    int has_frame;             /* last_frame holds a valid baseline */
    int baseline_known;        /* last_frame came from the cache, not a guess */
    int partial_mode;          /* 1 = partial waveform loaded (init_fast) */
    int rearm;                 /* re-arm the partial waveform before each drive */
    int partial_count;         /* partial refreshes since last full */
    int full_interval;         /* force a full refresh every N partials */
    long last_full_ms;         /* monotonic ms of the last full refresh */
    long full_interval_min_ms; /* min ms between forced full refreshes */
};

/* --- transport primitives (einkdrv_core.c) ------------------------------ */

/* command byte: DC low, then one SPI byte */
int einkdrv__cmd(einkdrv *d, uint8_t cmd);
/* data byte: DC high, then one SPI byte */
int einkdrv__data(einkdrv *d, uint8_t data);
/* data block: DC high once, then n bytes — the exact shape of every RAM
 * write (0x10 / 0x13 / LUT), so no refresh path re-implements the loop */
int einkdrv__block(einkdrv *d, const uint8_t *buf, size_t n);
/* wait while BUSY_N is LOW (active low: L = busy) */
void einkdrv__busy_wait(einkdrv *d);


/* 0x12 display refresh + the 1 ms settle the SDK uses + BUSY wait */
int einkdrv__refresh(einkdrv *d);
/* record `frame` as the true panel baseline, clear the dirty flags */
void einkdrv__commit(einkdrv *d, const uint8_t *frame);

/* --- waveform (einkdrv_waveform.c) -------------------------------------- */

/* Write the 5 x 42-byte 4G LUT to 0x20..0x24 (VCOM/WW/BW/WB/BB). */
int einkdrv__write_lut(einkdrv *d);

/* --- shared init/display helpers --------------------------------------- */

/* 100 ms settle + RST pulse (20 low / 20 high) — shared by both inits. */
int einkdrv__reset(einkdrv *d);

/* The cold register programme (einkdrv_setup.c): everything einkdrv_init()
 * writes after the reset. Separate because it is a data sheet sequence. */
int einkdrv__panel_setup(einkdrv *d);

/* Bounding box of the changed bytes between two packed frames.
 * Returns 0 when the frames are identical (nothing to drive). */
/* All-black baseline, defined in einkdrv_display.c. */
extern const uint8_t einkdrv__zero_frame[EPD_FRAME_BYTES];

int einkdrv__dirty_box(const uint8_t *a, const uint8_t *b,
                       int *x0, int *y0, int *x1, int *y1);

#endif /* EINKDRV_INTERNAL_H */
