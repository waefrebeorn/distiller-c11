/* menu_state_launch.c - running an app without losing the panel.
 *
 * The SPI panel and the SAM UART are single-owner resources. v1's hand-over is
 * the contract here: stop reading the buttons, release the panel, sync, run the
 * app in its own session, then take the panel back and repaint.
 *
 * The session lock is held across the whole launch, so a second button press
 * waits instead of touching hardware an app currently owns.
 */

#define _POSIX_C_SOURCE 200809L

#include "menu_state_internal.h"
#include "menu_launch.h"

#include <stdio.h>
#include <string.h>

#include "hw/einkdrv/einkdrv_pi.h"

void menu_set_apps(menu_state *m, const char *const *scripts, const char *apps_dir,
                   const char *cmd_prefix, const char *python, int timeout_ms)
{
    if (m == NULL || scripts == NULL) {
        return;
    }
    pthread_mutex_lock(&m->lock);
    for (size_t i = 0; i < m->count; i++) {
        if (scripts[i] != NULL) {
            snprintf(m->scripts[i], sizeof(m->scripts[i]), "%s", scripts[i]);
        }
    }
    if (apps_dir != NULL) {
        snprintf(m->apps_dir, sizeof(m->apps_dir), "%s", apps_dir);
    }
    if (cmd_prefix != NULL) {
        snprintf(m->cmd_prefix, sizeof(m->cmd_prefix), "%s", cmd_prefix);
    }
    if (python != NULL) {
        snprintf(m->python, sizeof(m->python), "%s", python);
    }
    m->launch_timeout_ms = timeout_ms;
    pthread_mutex_unlock(&m->lock);
}

int menu_selected_launchable(const menu_state *m)
{
    if (m == NULL || m->selected >= MENU_MAX_ITEMS) {
        return 0;
    }
    return m->scripts[m->selected][0] != 0;
}

int menu_launch_selected(menu_state *m)
{
    if (m == NULL) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    if (m->scripts[m->selected][0] == 0) {
        pthread_mutex_unlock(&m->lock);
        return -1;
    }
    const char *script = m->scripts[m->selected];
    char cmd[512];
    const int is_py = (strstr(script, ".py") != NULL);
    const int has_slash = (strchr(script, '/') != NULL);
    /* Registry entries are bare file names ("app_gallery.py") that live in the
     * SDK's examples dir, so the prefix puts them where v1 looks for them. */
    char rel[256];
    if (has_slash) {
        snprintf(rel, sizeof(rel), "%s", script);
    } else if (m->cmd_prefix[0] != 0) {
        snprintf(rel, sizeof(rel), "%s%s", m->cmd_prefix, script);
    } else {
        snprintf(rel, sizeof(rel), "./%s", script); /* sh does not search "." */
    }
    if (is_py && m->python[0] != 0) {
        snprintf(cmd, sizeof(cmd), "%s %s", m->python, rel);
    } else {
        snprintf(cmd, sizeof(cmd), "%s", rel);
    }

    /* Hand the hardware over: the app needs the panel (and may need the UART),
     * and a second owner would split both. */
    if (m->panel_open) {
        einkdrv_pi_close();
        m->panel_open = 0;
    }
    m->last_action_ms = menu_now_ms();
    const int rc = menu_launch(cmd, m->apps_dir, m->launch_timeout_ms);

    /* Take it back and put our content on the glass again. No white slate: the
     * frame we repaint covers the whole panel, and a 4G boot here costs ~6 s on
     * every app exit. */
    if (einkdrv_pi_open() == 0) {
        m->panel_open = 1;
        if (einkdrv_pi_init_fast() == 0 && m->have_frame) {
            if (einkdrv_pi_display(m->frame) == 0) {
                m->quality_due = 1;
            }
        }
    }
    m->last_action_ms = menu_now_ms();
    pthread_mutex_unlock(&m->lock);
    return rc;
}
