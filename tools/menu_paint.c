/* menu_paint.c — the press path: one partial drive, and the hand-off to the thread
 * that owns the panel.
 *
 * menu_apply()            render + partial refresh      ~610 ms per interaction
 * menu_take_dirty()       "the selection changed" -> the single panel thread
 *
 * The press itself must not drive the panel: a quality redraw can be in progress, and
 * a press that waited behind it was measured at 5.7 s. So presses mark the glass
 * stale and return in under a millisecond, and this file is where that mark is taken
 * exactly once.
 *
 * The other two panel moves have their own files: menu_quality.c (the 4G contrast
 * pass) and menu_repaint.c (after a child app).
 */

#include "menu_state_internal.h"

#include "hw/einkdrv/einkdrv_pi.h"

int menu_apply(menu_state *m)
{
    if (m == NULL) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    int rc = menu_render_locked(m);
    if (rc == 0) {
        rc = einkdrv_pi_display_partial(m->frame);
    }
    m->last_action_ms = menu_now_ms();
    if (rc == 0) {
        m->quality_due = 1;
    }
    pthread_mutex_unlock(&m->lock);
    return rc;
}

/* The press path marks the glass stale and returns; this is the one place that
 * hands the request to the single panel-owning thread. */
int menu_take_dirty(menu_state *m)
{
    if (m == NULL) {
        return 0;
    }
    pthread_mutex_lock(&m->lock);
    int d = 0;
    if (m->panel_open) { /* a child app owns the panel: leave the request queued */
        d = m->dirty;
        m->dirty = 0;
    }
    pthread_mutex_unlock(&m->lock);
    return d;
}
