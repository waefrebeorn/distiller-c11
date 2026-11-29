#ifndef EINKDRV_PI_H
#define EINKDRV_PI_H

/* einkdrv_pi.h — the CM4/CM5 device transport for einkdrv (spidev + gpiochip).
 *
 * One process owns the panel for the life of the session: open() once, init()
 * once, then display()/display_partial() per frame with no per-frame reset.
 * close() releases the GPIO line handles + spidev so a child app (or the
 * Python stack) can take the panel without a reboot.
 *
 * These calls are Linux-only; the host/unit-test path uses einkdrv_create()
 * with an injected ops vtable instead.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Open gpiochip0 + spidev0.0 and build the driver. 0 on success. */
int einkdrv_pi_open(void);

/* Release the gpio line handles + spidev fd (panel stays powered). */
int einkdrv_pi_close(void);

/* Reset + power on + VCOM, and load the full LUT. ~400ms on CM4. */
/* 1 when this session knows what the panel is showing: a first paint can then be
 * a partial drive instead of a 6-second slate. */
int einkdrv_pi_has_baseline(void);

int einkdrv_pi_init(void);

/* Partial-LUT fast init (0xE5 0x6E / 0x50 0xD7, the v1 epd_init_part truth). */
int einkdrv_pi_init_fast(void);

/* Bring a session up the fast way: full init + one white refresh + switch to
 * the partial waveform. After this, display() is the ~0.43 s path. */
int einkdrv_pi_boot(void);

/* PLL frame-rate register override (0x30). See einkdrv_set_pll. */
int einkdrv_pi_set_pll(uint8_t pll);

/* Drive one packed 240x416 frame (EPD_FRAME_BYTES, MSB-first, 1 = white). */
int einkdrv_pi_display(const uint8_t *frame);

/* Drive only the rows that changed since the last frame. */
int einkdrv_pi_display_partial(const uint8_t *frame);

/* Re-arm the partial waveform before each drive (default on). See
 * einkdrv_set_rearm: 0 is the fastest path, 1 is the clean one. */
int einkdrv_pi_set_rearm(int enabled);

/* Force a full refresh every N partials (ghosting hygiene). 0 disables. */
int einkdrv_pi_set_full_interval(int interval);

/* Redraw the current frame on the 4G waveform (contrast/residue reset). */
int einkdrv_pi_refresh_quality(const uint8_t *frame);

/* Drive the whole panel white and reset the partial baseline. */
int einkdrv_pi_white_refresh(void);

/* Clear a rectangle to white without touching the rest of the frame. */
int einkdrv_pi_clear_region(int x0, int y0, int w, int h);

/* Power off + deep sleep. */
int einkdrv_pi_sleep(void);

#ifdef __cplusplus
}
#endif

#endif /* EINKDRV_PI_H */
