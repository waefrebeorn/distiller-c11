/* gallery_browse.c — the input loop, once the first page is already up.
 *
 * This is the file another native app should read: a panel page is up, the keys
 * arrive from src/ui/input/appkeys, and every move is one partial repaint. The
 * loop is deliberately a poll with a short sleep rather than a condvar, because
 * the buttons arrive on the SAM monitor thread and the panel drive dominates any
 * wake-up latency anyway.
 *
 * The trailing row (index == count) is "back", exactly like v1: UP from the first
 * image wraps to it, SELECT there leaves, and SELECT on an image just keeps
 * looking.
 */

#define _POSIX_C_SOURCE 200809L

#include "apps/gallery/gallery_session_internal.h"

#include <stdatomic.h>
#include <stdio.h>
#include <time.h>

#include "apps/gallery/gallery_scan.h"
#include "apps/gallery/gallery_view.h"
#include "hw/einkdrv/einkdrv.h"
#include "hw/einkdrv/einkdrv_pi.h"
#include "port/now.h"
#include "ui/input/appkeys.h"

static atomic_int g_quit;
static atomic_int g_pending; /* 1 up, 2 down, 4 select */

static void on_key(void *user, app_key key)
{
    (void)user;
    switch (key) {
    case APP_KEY_SHUTDOWN:
        atomic_store(&g_quit, 1);
        break;
    case APP_KEY_UP:
        atomic_store(&g_pending, 1);
        break;
    case APP_KEY_DOWN:
        atomic_store(&g_pending, 2);
        break;
    case APP_KEY_SELECT:
        atomic_store(&g_pending, 4);
        break;
    default:
        break;
    }
}

int gallery_browse_wanted(const gallery_visit *v)
{
    return v->show && v->o->shot < 0;
}

/* Move the selection and repaint if it now points at an image. */
static void show_selected(gallery_visit *v)
{
    if (v->sel >= v->list->count) {
        return; /* the back row is not an image */
    }
    char err[128];
    if (gallery_render(v->list->paths[v->sel], EPD_WIDTH, EPD_HEIGHT, v->frame,
                       EPD_FRAME_BYTES, err, sizeof(err)) != 0) {
        fprintf(stderr, "gallery: %s\n", err);
        return;
    }
    einkdrv_pi_display_partial(v->frame);
    fprintf(stderr, "gallery: %zu/%zu %s\n", v->sel, v->list->count,
            gallery_basename(v->list->paths[v->sel]));
}

int gallery_browse(gallery_visit *v)
{
    app_keys *keys = NULL;
    if (v->o->buttons_dev != NULL) {
        keys = app_keys_open(v->o->buttons_dev, 9600, on_key, NULL);
        if (keys == NULL) {
            fprintf(stderr, "gallery: no buttons (%s)\n", v->o->buttons_dev);
        }
    }

    atomic_store(&g_quit, 0);
    atomic_store(&g_pending, 0);
    const long started = now_s();

    while (!atomic_load(&g_quit)) {
        const int key = atomic_exchange(&g_pending, 0);
        if (key == 0) {
            struct timespec tick = { .tv_sec = 0, .tv_nsec = 40 * 1000000L };
            nanosleep(&tick, NULL);
            if (v->o->timeout_s > 0 && now_s() - started >= v->o->timeout_s) {
                break;
            }
            continue;
        }
        if (key == 1) { /* up: wraps to the trailing "back" row */
            v->sel = (v->sel == 0) ? v->list->count : v->sel - 1;
        } else if (key == 2) { /* down */
            v->sel = (v->sel + 1) % (v->list->count + 1);
        } else if (key == 4) { /* select */
            if (v->sel >= v->list->count) {
                break; /* the "back" row leaves */
            }
            continue; /* selecting an image just keeps showing it */
        }
        show_selected(v);
    }

    app_keys_close(keys);
    return 0;
}
