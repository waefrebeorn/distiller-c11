/* menu_routes.c - what a button press means.
 *
 * Both input paths land here: the dashboard's /btn/<name> and the SAM hardware
 * buttons, so there is one place that decides what up/down/select do and one
 * place that knows the panel is handed over during a launch.
 */

#define _POSIX_C_SOURCE 200809L

#include "menu_routes.h"

#include "menu_launch_task.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "menu_buttons.h"
#include "menu_state.h"

static const char *g_buttons_dev; /* NULL when the hardware buttons are off */
static int g_buttons_on;
static launch_task *g_launch;

void menu_routes_set_launch(launch_task *t) { g_launch = t; }

void menu_routes_set_buttons(const char *dev)
{
    g_buttons_dev = dev;
}

void menu_routes_set_buttons_state(int on)
{
    g_buttons_on = on;
}

/* Buttons the panel understands. Anything else is rejected by the server. */
int menu_routes_handle(void *ud, menu_req *r)
{
    menu_state *m = (menu_state *)ud;
    if (r->btn == NULL) { /* status */
        const int n = snprintf(r->out, r->cap,
                               "{\"count\":%zu,\"selected\":%zu,\"launch\":\"%s\",\"labels\":[",
                               menu_count(m), menu_selected(m),
                               launch_task_state_name(g_launch));
        int off = n;
        for (size_t i = 0; i < menu_count(m) && off < (int)r->cap - 8; i++) {
            off += snprintf(r->out + off, r->cap - (size_t)off, "%s\"%s\"",
                            i ? "," : "", menu_label(m, i));
        }
        snprintf(r->out + off, r->cap - (size_t)off, "]}");
        return 0;
    }
    int moved = 0;
    if (strcmp(r->btn, "up") == 0) {
        menu_move(m, -1);
        moved = 1;
    } else if (strcmp(r->btn, "down") == 0) {
        menu_move(m, 1);
        moved = 1;
    } else if (strcmp(r->btn, "select") == 0) {
        /* Launch whatever the registry says this row runs. The hand-over (stop the
         * SAM monitor, release the panel, run, take it back, repaint, restart the
         * monitor) belongs to the launch worker, so this answer does not wait for
         * the child to exit. */
        if (!menu_selected_launchable(m) || g_launch == NULL) {
            return -1;
        }
        return launch_task_submit(g_launch) == 0 ? 0 : -1;
    } else if (strncmp(r->btn, "app", 3) == 0) {
        /* Tap-to-launch from the dashboard: pick the row, then run it.
         *
         * The index must be checked against the menu, not just passed to
         * menu_select: that function refuses an out-of-range index and leaves the
         * selection alone, so without this check "GET /app/999" launched whatever
         * row happened to be selected — a request the browser can send by typo,
         * starting an app nobody asked for. */
        const char *digits = r->btn + 3;
        if (digits[0] < '0' || digits[0] > '9') {
            return -1; /* "apple" is not app 0 */
        }
        for (const char *p = digits; *p != '\0'; ++p) {
            if (*p < '0' || *p > '9') {
                return -1;
            }
        }
        const int idx = atoi(digits);
        if (idx < 0 || (size_t)idx >= menu_count(m)) {
            return -1;
        }
        menu_select(m, (size_t)idx);
        if (!menu_selected_launchable(m) || g_launch == NULL) {
            return -1;
        }
        return launch_task_submit(g_launch) == 0 ? 0 : -1;
    } else if (strcmp(r->btn, "back") == 0) {
        moved = 1;
    } else {
        return -1;
    }
    /* The press is recorded and answered; the repaint happens on the panel
     * thread. Driving here is what made a press during the 4G quality pass wait
     * 5.8 s for the lock. */
    return moved ? 0 : -1;
}

/* Hardware buttons share the daemon's state machine. */
void menu_routes_on_key(void *ud, int key)
{
    menu_state *m = (menu_state *)ud;
    if (key == 1 || key == 2) { /* up / down: the panel thread paints */
        menu_move(m, key == 1 ? -1 : 1);
    } else if (key == 8) { /* shutdown: leave the panel in a clean state */
        menu_quality(m);
    }
}
