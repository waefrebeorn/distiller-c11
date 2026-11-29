/* menu_vitals.c — the status bar's numbers, read from sysfs.
 *
 * Split out of menu_state.c because it is the only part of the session state that
 * talks to the machine (gui_status_probe reads the fuel gauge and the wireless
 * interface) while the rest is pure bookkeeping. An unreadable gauge leaves the
 * previous value alone rather than clearing it: on this board the gauge is silent on
 * i2c 0x55, so "no reading" is the normal case, not an error to display.
 */

#include "menu_state_internal.h"

#include <stdio.h>
#include <string.h>

#include "ui/gui/gui_status.h"

/* Returns 1 when the vitals changed (the caller repaints), 0 otherwise. */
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
    const int changed = (st.battery_pct != m->battery_pct) ||
                        (st.wifi != m->wifi_ok) ||
                        (strcmp(st.ip, m->ip) != 0);
    m->battery_pct = st.battery_pct;
    m->wifi_ok = st.wifi;
    snprintf(m->ip, sizeof(m->ip), "%s", st.ip);
    pthread_mutex_unlock(&m->lock);
    return changed;
}

