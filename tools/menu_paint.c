/* menu_paint.c — putting a frame on the glass: the two panel moves.
 *
 * Kept apart from menu_state.c because these are the only two functions in the
 * menu that drive the panel, and they are the two with a cost the rest of the
 * code must respect:
 *
 *   menu_apply()    render + partial refresh   ~610 ms   interaction
 *   menu_quality()  4G redraw of the cached frame ~6.1 s  idle only
 *
 * The frame is cached in the session, so a quality redraw sends exactly what is
 * already on the glass instead of re-rendering something subtly different (the
 * vitals could have changed between the two).
 */

#include "menu_state_internal.h"

#include <pthread.h>
#include <stddef.h>

#include "hw/einkdrv/einkdrv_pi.h"

/* Build the packed frame for the current state into m->frame. Caller holds the
 * lock (it reads selected/items/vitals). */
static int render_locked(menu_state *m)
{
    gui_shell *g = gui_shell_create(EPD_WIDTH, EPD_HEIGHT);
    if (g == NULL) {
        return -1;
    }
    gui_shell_set_status(g, m->battery_pct, m->wifi_ok);
    if (gui_shell_set_menu(g, m->items, m->count) != 0) {
        gui_shell_free(g);
        return -1;
    }
    for (size_t i = 0; i < m->selected; i++) {
        gui_shell_navigate(g, 1);
    }
    const int rc = gui_shell_render(g, m->frame);
    gui_shell_free(g);
    if (rc == 0) {
        m->have_frame = 1;
    }
    return rc;
}

int menu_apply(menu_state *m)
{
    if (m == NULL) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    int rc = render_locked(m);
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

int menu_quality(menu_state *m)
{
    if (m == NULL) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    int rc = m->have_frame ? 0 : render_locked(m);
    if (rc == 0) {
        rc = einkdrv_pi_refresh_quality(m->frame);
        if (rc == 0) {
            m->quality_due = 0;
        }
    }
    pthread_mutex_unlock(&m->lock);
    return rc;
}
