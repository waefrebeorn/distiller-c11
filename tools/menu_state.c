/* menu_state.c — the menu session: labels, selection, panel, dirty policy.
 *
 * Owns the one panel handle. Rendering goes through the shared C11 renderer
 * (gui_shell_*) and the packed frame is cached, so a quality refresh can redraw
 * the exact frame that is on the glass without re-rendering it.
 */

#define _POSIX_C_SOURCE 200809L

#include "menu_state_internal.h"

#include <pthread.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hw/einkdrv/einkdrv.h"
#include "hw/einkdrv/einkdrv_pi.h"
#include "ui/gui/gui.h"
#include "ui/gui/gui_status.h"


menu_state *menu_open(const char *const *labels, size_t count, size_t selected)
{
    if (labels == NULL || count == 0 || count > MENU_MAX_ITEMS) {
        return NULL;
    }
    menu_state *m = calloc(1, sizeof(*m));
    if (m == NULL) {
        return NULL;
    }
    m->battery_pct = -1;
    m->wifi_ok = -1;
    pthread_mutex_init(&m->lock, NULL);
    m->count = count;
    m->selected = (selected < count) ? selected : 0;
    for (size_t i = 0; i < count; i++) {
        snprintf(m->items[i].label, sizeof(m->items[i].label), "%s", labels[i]);
        snprintf(m->items[i].app_id, sizeof(m->items[i].app_id), "app%zu", i);
    }
    if (einkdrv_pi_open() != 0) {
        free(m);
        return NULL;
    }
    m->panel_open = 1;
    if (einkdrv_pi_boot() != 0) { /* full init + white slate + partial mode */
        einkdrv_pi_close();
        free(m);
        return NULL;
    }
    m->last_action_ms = menu_now_ms();
    return m;
}

void menu_close(menu_state *m)
{
    if (m == NULL) {
        return;
    }
    if (m->panel_open) {
        einkdrv_pi_close();
    }
    pthread_mutex_destroy(&m->lock);
    free(m);
}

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
    int rc = gui_shell_render(g, m->frame);
    gui_shell_free(g);
    if (rc == 0) {
        m->have_frame = 1;
    }
    return rc;
}

int menu_move(menu_state *m, int dir)
{
    if (m == NULL) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    if (dir < 0) {
        m->selected = (m->selected == 0) ? m->count - 1 : m->selected - 1;
    } else {
        m->selected = (m->selected + 1) % m->count;
    }
    const int sel = (int)m->selected;
    m->last_action_ms = menu_now_ms();
    pthread_mutex_unlock(&m->lock);
    return sel;
}

size_t menu_select(menu_state *m, size_t index)
{
    if (m == NULL) {
        return 0;
    }
    pthread_mutex_lock(&m->lock);
    if (index < m->count) {
        m->selected = index;
    }
    const size_t sel = m->selected;
    m->last_action_ms = menu_now_ms();
    pthread_mutex_unlock(&m->lock);
    return sel;
}

size_t menu_selected(const menu_state *m) { return m ? m->selected : 0; }
size_t menu_count(const menu_state *m) { return m ? m->count : 0; }

const char *menu_label(const menu_state *m, size_t i)
{
    if (m == NULL || i >= m->count) {
        return "";
    }
    return m->items[i].label;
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

int menu_refresh_status(menu_state *m)
{
    if (m == NULL) {
        return 0;
    }
    gui_status st;
    if (gui_status_probe(&st) != 0) {
        return 0;
    }
    pthread_mutex_lock(&m->lock);
    const int changed = (st.battery_pct != m->battery_pct) || (st.wifi != m->wifi_ok);
    m->battery_pct = st.battery_pct;
    m->wifi_ok = st.wifi;
    pthread_mutex_unlock(&m->lock);
    return changed;
}

int menu_quality_due(const menu_state *m)
{
    return m ? m->quality_due : 0;
}

long menu_idle_ms(const menu_state *m)
{
    if (m == NULL) {
        return 0;
    }
    return menu_now_ms() - m->last_action_ms;
}
