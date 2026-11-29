/* menu_repaint.c — putting the menu back on the glass after an app owned the panel.
 *
 * This is the most-measured path in the menu, and both of its branches exist because
 * the naive version was wrong in a way that only the glass could show:
 *
 *   baseline known    the child recorded the frame it drove, so the panel really
 *                     holds that page and a partial transition back is computed
 *                     correctly. init_fast + display() — measured 1.27-1.32 s for the
 *                     whole launch round trip.
 *   baseline unknown  nothing recorded since a power cycle, or a foreign driver (v1's
 *                     python apps) painted the glass: slate first, because a partial
 *                     drive against a guessed baseline leaves the app's page visible
 *                     under the menu. ~6.5 s, once.
 *
 * Both end with display(), not display_partial(): the full write drives every row,
 * while the partial path only nudges pixels it believes changed.
 *
 * Caller holds the session lock and the panel must already be open.
 */

#include "menu_state_internal.h"

#include "hw/einkdrv/einkdrv_pi.h"

#include <stdio.h>

int menu_repaint_after_launch(menu_state *m)
{
    if (m == NULL) {
        return -1;
    }
    if (!m->have_frame && menu_render_locked(m) != 0) {
        return -1;
    }
    int rc;
    if (einkdrv_pi_has_baseline()) {
        rc = einkdrv_pi_init_fast();
        if (rc == 0) {
            rc = einkdrv_pi_display(m->frame);
        }
        if (rc == 0) {
            m->quality_due = 1;
            m->dirty = 0;
            return 0;
        }
        fprintf(stderr, "repaint: fast path failed (%d), slating\n", rc);
    }
    if (einkdrv_pi_boot() != 0) {
        fprintf(stderr, "repaint: boot failed, menu not guaranteed\n");
        return -1;
    }
    if (einkdrv_pi_display(m->frame) != 0) {
        fprintf(stderr, "repaint: display after boot failed\n");
        return -1;
    }
    m->quality_due = 1;
    return 0;
}
