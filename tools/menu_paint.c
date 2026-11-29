/* menu_paint.c — putting a frame on the glass: the panel moves the menu makes.
 *
 * Kept apart from menu_state.c because these are the only functions in the menu
 * that drive the panel, and they are the ones with a cost the rest of the code
 * must respect:
 *
 *   menu_apply()                render + partial refresh       ~610 ms interaction
 *   menu_quality()              4G redraw of the cached frame   ~6.1 s idle only
 *   menu_repaint_after_launch()  slate + partial after an app   ~6.5 s app exit
 *
 * The frame is cached in the session, so a quality redraw sends exactly what is
 * already on the glass instead of re-rendering something subtly different (the
 * vitals could have changed between the two).
 */

#include "menu_state_internal.h"

#include <pthread.h>
#include <stddef.h>
#include <stdio.h>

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

/* Repaint after an app owned the panel. Caller holds the session lock.
 *
 * Slate first, then paint. A "fast" repaint looks right in code and is wrong on
 * the glass: the new session assumes a black baseline while the panel still
 * holds whatever the app left, so a partial drive only nudges each pixel and the
 * app's image stays visible under the menu — measured on this panel as a menu
 * legible over a ghosted photo. boot() gives a real white slate on the 4G
 * waveform and switches back to partial, which is the only order that clears an
 * unknown page. It costs ~6 s, once per app exit, and a clean menu after a
 * hand-over is worth more than that second.
 */
int menu_repaint_after_launch(menu_state *m)
{
    if (m == NULL) {
        return -1;
    }
    if (!m->have_frame && render_locked(m) != 0) {
        return -1;
    }
    /* Two cases, and the driver tells us which:
     *
     *   baseline known   the child recorded what it drove, so the panel really
     *                    holds that page and a partial transition back to the menu
     *                    is computed correctly — ~0.6 s.
     *   baseline unknown nothing recorded since a power cycle or a cleared cache:
     *                    slate first, because a partial drive against a guessed
     *                    baseline leaves the app's page on the glass (measured:
     *                    the menu came back as a dark half-driven page).
     *
     * Both end with display(), not display_partial(): the full write drives every
     * row, the partial path only nudges changed pixels.
     */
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
        fprintf(stderr, "repaint: boot failed, menu not guaranteed");
        fprintf(stderr, "\n");
        return -1;
    }
    if (einkdrv_pi_display(m->frame) != 0) {
        fprintf(stderr, "repaint: display after boot failed");
        fprintf(stderr, "\n");
        return -1;
    }
    m->quality_due = 1;
    return 0;
}
