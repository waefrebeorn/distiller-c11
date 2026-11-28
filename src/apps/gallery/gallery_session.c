/* gallery_session.c — the panel visit: first paint, then browse.
 *
 * Everything panel-shaped lives here; the buttons come from src/ui/input/appkeys
 * (shared with the menu daemon) and gallery_main only decides *whether* to start
 * a session. The waveform choice is explicit because it is
 * the difference between a crisp page and a grey one (see the drive-truth
 * reference): 1-bit content wants the partial waveform, never the 4G LUT.
 */

#define _POSIX_C_SOURCE 200809L

#include "apps/gallery/gallery_session.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "apps/gallery/gallery_paint.h"
#include "apps/gallery/gallery_view.h"
#include "port/now.h"
#include "hw/einkdrv/einkdrv.h"
#include "hw/einkdrv/einkdrv_pi.h"
#include "ui/input/appkeys.h"

static atomic_int g_quit;
static atomic_int g_pending; /* 1 up, 2 down, 4 select */

/* The gallery's input policy: one pending key slot, last press wins, shutdown
 * quits. The SAM plumbing itself is appkeys, shared with the menu daemon. */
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

int gallery_session(const gallery_list *list, const gallery_opts *o)
{
    if (list == NULL || o == NULL || list->count == 0) {
        return 1;
    }
    uint8_t *frame = malloc(EPD_FRAME_BYTES);
    if (frame == NULL) {
        return 1;
    }
    /* index == count is the trailing "back" row, as in v1. */
    size_t sel = (o->shot >= 0) ? (size_t)o->shot : 0;
    if (sel >= list->count) {
        sel = list->count - 1;
    }

    const int show = !o->no_panel;
    if (show && einkdrv_pi_open() != 0) {
        fprintf(stderr, "gallery: panel unavailable\n");
        free(frame);
        return 2;
    }
    char err[128];
    if (gallery_render(list->paths[sel], EPD_WIDTH, EPD_HEIGHT, frame,
                       EPD_FRAME_BYTES, err, sizeof(err)) != 0) {
        fprintf(stderr, "gallery: %s\n", err);
        if (show) {
            einkdrv_pi_close();
        }
        free(frame);
        return 2;
    }
    if (show && gallery_first_paint(frame, o->wave) != 0) {
        fprintf(stderr, "gallery: first paint failed\n");
        einkdrv_pi_close();
        free(frame);
        return 2;
    }
    fprintf(stderr, "gallery: %zu/%zu %s\n", sel, list->count,
            gallery_basename(list->paths[sel]));

    if (o->save_path != NULL) {
        gallery_save_pbm(o->save_path, frame);
    }
    if (o->shot >= 0 || !show) { /* one frame, no input loop */
        if (show) {
            einkdrv_pi_close();
        }
        free(frame);
        return 0;
    }

    app_keys *keys = NULL;
    if (o->buttons_dev != NULL) {
        keys = app_keys_open(o->buttons_dev, 9600, on_key, NULL);
        if (keys == NULL) {
            fprintf(stderr, "gallery: no buttons (%s)\n", o->buttons_dev);
        }
    }

    const long started = now_s();
    while (!atomic_load(&g_quit)) {
        const int key = atomic_exchange(&g_pending, 0);
        if (key == 0) {
            struct timespec tick = {.tv_sec = 0, .tv_nsec = 40 * 1000000L};
            nanosleep(&tick, NULL);
            if (o->timeout_s > 0 && now_s() - started >= o->timeout_s) {
                break;
            }
            continue;
        }
        if (key == 1) { /* up: wraps to the trailing "back" row */
            sel = (sel == 0) ? list->count : sel - 1;
        } else if (key == 2) { /* down */
            sel = (sel + 1) % (list->count + 1);
        } else if (key == 4) { /* select */
            if (sel >= list->count) { /* the "back" row leaves */
                break;
            }
            continue; /* selecting an image just keeps showing it */
        }
        if (sel >= list->count) {
            continue; /* the back row is not an image */
        }
        if (gallery_render(list->paths[sel], EPD_WIDTH, EPD_HEIGHT, frame,
                           EPD_FRAME_BYTES, err, sizeof(err)) == 0) {
            einkdrv_pi_display_partial(frame);
            fprintf(stderr, "gallery: %zu/%zu %s\n", sel, list->count,
                    gallery_basename(list->paths[sel]));
        } else {
            fprintf(stderr, "gallery: %s\n", err);
        }
    }

    app_keys_close(keys);
    einkdrv_pi_close();
    free(frame);
    return 0;
}
