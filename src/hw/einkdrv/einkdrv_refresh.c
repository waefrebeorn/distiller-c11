/* einkdrv_refresh.c — the two "when do we rescan everything" moves.
 *
 *   white_refresh()    genuine black->white drive: the only call that resets the
 *                      baseline to a known state. Requires the 4G waveform, so it
 *                      switches waveforms around itself.
 *   refresh_quality()  redraw the CURRENT frame on the 4G waveform, then return
 *                      to partial mode. Contrast comes back (measured 0.70 ->
 *                      0.82) without flashing the content away.
 *
 * Both are ~6 s at this panel: they belong on idle, app entry, or boot — never
 * inside an interaction. The fast interaction path is display_partial().
 */

#include "einkdrv_internal.h"

#include <string.h>

/* The refresh books the drive: 0x12 starts it, the settle delay is the one
 * the SDK uses, and BUSY is the only honest end-of-drive signal. */
int einkdrv__refresh(einkdrv *d)
{
    if (einkdrv__cmd(d, 0x12) != 0) {
        return -1;
    }
    d->ops.delay_ms(d->ops.user, 1); /* settle delay the SDK uses */
    einkdrv__busy_wait(d);
    return 0;
}



#define WHITE_FRAME_BYTE 0xFF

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
     * change, so the panel really is clean white afterwards and last_frame =
     * white is then the truth. */
    uint8_t white[EPD_FRAME_BYTES];
    memset(white, WHITE_FRAME_BYTE, sizeof(white));
    if (einkdrv__cmd(d, 0x10) != 0 ||
        einkdrv__block(d, einkdrv__zero_frame, EPD_FRAME_BYTES) != 0) {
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
