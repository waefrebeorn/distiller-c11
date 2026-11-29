/* menu_render.c — build the packed frame for the current state.
 *
 * One renderer for three callers: the interaction paint, the idle quality redraw and
 * the repaint after an app. They differ in which waveform they drive and when, never
 * in what the menu looks like — so there is one place that decides what the page is,
 * and a change to the layout cannot reach one path and miss the others.
 *
 * Caller holds the session lock: it reads selected/count/vitals.
 */

#include "menu_state_internal.h"

#include <stddef.h>

int menu_render_locked(menu_state *m)
{
    gui_shell *g = gui_shell_create(EPD_WIDTH, EPD_HEIGHT);
    if (g == NULL) {
        return -1;
    }
    gui_shell_set_status(g, m->battery_pct, m->wifi_ok);
    gui_shell_set_ip(g, m->ip);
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
