/* menu_quality.c — the 4G redraw that puts contrast back into the page.
 *
 * Repeated partial updates leave the panel lighter than it should be (measured:
 * dark 4.9% -> 0.6% after three sweeps, contrast 73.9% -> 59.8%), so every so often
 * the whole page is driven on the 4G waveform. That costs ~6.1 s, which is why it is
 * never on the press path — the caller decides when the panel has been idle long
 * enough, and menu_quality() only carries it out.
 *
 * It repaints the *cached* frame rather than re-rendering: the frame is what is on
 * the glass, so redrawing it is a contrast pass; re-rendering could fold in a fresh
 * battery reading and turn a maintenance step into a visible edit.
 */

#include "menu_state_internal.h"

#include "hw/einkdrv/einkdrv_pi.h"

int menu_quality(menu_state *m)
{
    if (m == NULL) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    int rc = m->have_frame ? 0 : menu_render_locked(m);
    if (rc == 0) {
        rc = einkdrv_pi_refresh_quality(m->frame);
        if (rc == 0) {
            m->quality_due = 0;
        }
    }
    pthread_mutex_unlock(&m->lock);
    return rc;
}
