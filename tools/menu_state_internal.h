#ifndef MENU_STATE_INTERNAL_H
#define MENU_STATE_INTERNAL_H

/* menu_state_internal.h - the session struct, shared by the two menu_state TUs.
 *
 * File map:
 *   menu_state.c         lifecycle, labels, selection, vitals, idle policy
 *   menu_render.c        what the page is (one renderer, three callers)
 *   menu_paint.c         the press path: partial apply, and the dirty hand-off
 *   menu_quality.c       the 4G redraw that restores contrast
 *   menu_repaint.c       putting the menu back after an app owned the panel
 *   menu_state_launch.c  app hand-over: release panel, run, take it back
 */

#include "menu_state.h"

#include <pthread.h>
#include <stdint.h>
#include <time.h>

#include "hw/einkdrv/einkdrv.h"
#include "port/now.h"
#include "ui/gui/gui.h"

#define MENU_MAX_ITEMS 16
#define MENU_LABEL_MAX 48

struct menu_state {
    pthread_mutex_t lock;
    gui_menu_item items[MENU_MAX_ITEMS];
    char scripts[MENU_MAX_ITEMS][128];
    char apps_dir[256];
    char cmd_prefix[64];
    char python[256];
    int launch_timeout_ms;
    int battery_pct;
    int wifi_ok;
    char ip[16];      /* the address the header shows; empty when unknown */
    size_t count;
    size_t selected;
    uint8_t frame[EPD_FRAME_BYTES];
    int have_frame;
    int quality_due;
    int dirty;        /* the selection changed and the glass is stale */
    int panel_open;
    int launching;    /* a child owns the panel right now */
    long last_action_ms;
};

/* Build the packed frame for the current state into m->frame. Caller holds the
 * lock (it reads selected/count/vitals). */
int menu_render_locked(menu_state *m);

/* Put the menu back on the glass after an app owned the panel. Caller holds the
 * session lock; the panel must already be open. Logs and falls back to a boot. */
int menu_repaint_after_launch(menu_state *m);

/* 1 while a child owns the panel. */
int menu_launch_busy(menu_state *m);


#endif /* MENU_STATE_INTERNAL_H */
