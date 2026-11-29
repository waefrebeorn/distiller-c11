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
#include "menu_launch_cmd.h"

#include <stdio.h>
#include <string.h>

#include "hw/einkdrv/einkdrv_baseline.h"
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

    /* Snapshot everything the child needs, then let go of the state lock: holding
     * it for the child's whole run is what made a button press wait 12.8 s behind
     * a launch. panel_open is the ownership token instead — the panel thread
     * already refuses to drive while it is clear. */
    pthread_mutex_lock(&m->lock);
    if (m->launching || !m->panel_open) {
        pthread_mutex_unlock(&m->lock);
        return -1; /* one child at a time, and the panel must be ours to hand over */
    }
    char cmd[512];
    char cwd[256];
    if (menu_launch_cmd_build(cmd, sizeof(cmd), m->scripts[m->selected],
                              m->cmd_prefix, m->python) != 0) {
        pthread_mutex_unlock(&m->lock);
        return -1;
    }
    snprintf(cwd, sizeof(cwd), "%s", m->apps_dir);
    const int timeout_ms = m->launch_timeout_ms;
    /* What the cache holds now. After the child exits, an unchanged fingerprint
     * means the child painted the glass with something other than this driver (v1's
     * python apps do), so our baseline describes a page that is no longer there. */
    const uint32_t baseline_before = einkdrv_baseline_fingerprint();
    m->launching = 1;
    m->panel_open = 0;
    m->last_action_ms = menu_now_ms();
    pthread_mutex_unlock(&m->lock);

    /* Hand the hardware over: the app needs the panel (and may need the UART), and
     * a second owner would split both. */
    einkdrv_pi_close();
    const int rc = menu_launch(cmd, cwd, timeout_ms);

    /* Take it back and put our content on the glass again. */
    pthread_mutex_lock(&m->lock);
    if (einkdrv_baseline_fingerprint() == baseline_before) {
        /* Measured on the v1 gallery: with a stale baseline the repaint drives a
         * transition from the menu to the menu, the panel keeps the app's page in
         * the middle of a half-driven menu, and nothing reports an error. Slating
         * is the honest answer. */
        fprintf(stderr, "launch: child did not record a baseline, slating\n");
        einkdrv_baseline_invalidate();
    }
    if (einkdrv_pi_open() != 0) {
        fprintf(stderr, "launch: panel reopen failed, menu not repainted\n");
    } else {
        m->panel_open = 1;
        if (menu_repaint_after_launch(m) != 0) {
            fprintf(stderr, "launch: repaint failed, panel is not ours\n");
        }
    }
    m->launching = 0;
    m->last_action_ms = menu_now_ms();
    pthread_mutex_unlock(&m->lock);
    return rc;
}

int menu_launch_busy(menu_state *m)
{
    if (m == NULL) {
        return 0;
    }
    pthread_mutex_lock(&m->lock);
    const int busy = m->launching;
    pthread_mutex_unlock(&m->lock);
    return busy;
}
