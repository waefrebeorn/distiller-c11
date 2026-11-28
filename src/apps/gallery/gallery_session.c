/* gallery_session.c — the panel visit: first paint, then browse.
 *
 * Everything panel- or button-shaped lives here; gallery_main only decides
 * *whether* to start a session. The waveform choice is explicit because it is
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

#include "apps/gallery/gallery_view.h"
#include "hw/einkdrv/einkdrv.h"
#include "hw/einkdrv/einkdrv_pi.h"
#include "hw/sam/sam.h"

static atomic_int g_quit;
static atomic_int g_pending; /* 1 up, 2 down, 4 select */

static void on_button(sam *s, uint8_t state, void *user)
{
    (void)s;
    (void)user;
    if (state & SAM_BTN_SHUTDOWN) {
        atomic_store(&g_quit, 1);
    }
    if (state & SAM_BTN_UP) {
        atomic_store(&g_pending, 1);
    } else if (state & SAM_BTN_DOWN) {
        atomic_store(&g_pending, 2);
    } else if (state & SAM_BTN_SELECT) {
        atomic_store(&g_pending, 4);
    }
}

static void on_info(sam *s, const char *line, void *user)
{
    (void)s;
    (void)line;
    (void)user;
}

static long now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec;
}

/* PBM (P4) of exactly the bytes the glass was given, for host-side checking. */
static void save_pbm(const char *path, const uint8_t *frame)
{
    FILE *out = fopen(path, "wb");
    if (out == NULL) {
        return;
    }
    fprintf(out, "P4\n%u %u\n", (unsigned)EPD_WIDTH, (unsigned)EPD_HEIGHT);
    fwrite(frame, 1, EPD_FRAME_BYTES, out);
    fclose(out);
}

/* First paint, by the waveform the caller asked for. */
static int first_paint(const uint8_t *frame, gallery_wave wave)
{
    switch (wave) {
    case GALLERY_WAVE_BOOT:
        if (einkdrv_pi_boot() != 0) {
            return -1;
        }
        return einkdrv_pi_display_partial(frame);
    case GALLERY_WAVE_4G:
        return einkdrv_pi_refresh_quality(frame);
    case GALLERY_WAVE_FAST:
    default:
        if (einkdrv_pi_init_fast() != 0) {
            return -1;
        }
        return einkdrv_pi_display(frame);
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
    if (show && first_paint(frame, o->wave) != 0) {
        fprintf(stderr, "gallery: first paint failed\n");
        einkdrv_pi_close();
        free(frame);
        return 2;
    }
    fprintf(stderr, "gallery: %zu/%zu %s\n", sel, list->count,
            gallery_basename(list->paths[sel]));

    if (o->save_path != NULL) {
        save_pbm(o->save_path, frame);
    }
    if (o->shot >= 0 || !show) { /* one frame, no input loop */
        if (show) {
            einkdrv_pi_close();
        }
        free(frame);
        return 0;
    }

    if (o->buttons_dev != NULL) {
        sam_callbacks cb = {.on_button = on_button, .on_info = on_info, .user = NULL};
        sam *s = sam_open(o->buttons_dev, 9600, &cb);
        if (s != NULL) {
            sam_start(s);
        } else {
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

    einkdrv_pi_close();
    free(frame);
    return 0;
}
