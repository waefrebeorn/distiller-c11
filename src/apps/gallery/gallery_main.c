/* gallery_main.c — the C11 image viewer the daemon launches in place of
 * app_gallery.py.
 *
 * Behaviour follows v1 so the device feels the same: a flat folder of images,
 * UP/DOWN to browse, SELECT on the last row ("back") to leave, partial refresh
 * per step so browsing does not flash.
 *
 * Modes:
 *   gallery                 interactive on the panel (buttons on /dev/ttyAMA3)
 *   gallery --list          print what it would show, no panel
 *   gallery --shot N        render item N to the panel once and exit (no input)
 *   gallery --dir PATH      folder to scan (default ./assets)
 *   gallery --timeout S     leave on its own after S seconds (0 = never)
 *
 * Exit code 0 on a normal leave, 2 on a panel error, 1 on setup errors.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "apps/gallery/gallery_scan.h"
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

int main(int argc, char **argv)
{
    const char *dir = "./assets";
    const char *buttons_dev = "/dev/ttyAMA3";
    int list_only = 0;
    int shot = -1;
    int timeout_s = 0;
    const char *save_path = NULL;
    int no_panel = 0;
    int wave_boot = 0; /* 1: white slate then partial */
    int wave_fast = 1; /* default: partial waveform (1-bit content; 4G
                        * under-drives white — measured 76 vs 50) */

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--dir") == 0 && i + 1 < argc) {
            dir = argv[++i];
        } else if (strcmp(argv[i], "--list") == 0) {
            list_only = 1;
        } else if (strcmp(argv[i], "--shot") == 0 && i + 1 < argc) {
            shot = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--timeout") == 0 && i + 1 < argc) {
            timeout_s = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--buttons") == 0 && i + 1 < argc) {
            buttons_dev = argv[++i];
        } else if (strcmp(argv[i], "--wave-fast") == 0) {
            wave_fast = 1;
        } else if (strcmp(argv[i], "--wave-4g") == 0) {
            wave_fast = 0;
        } else if (strcmp(argv[i], "--wave-boot") == 0) {
            wave_boot = 1;
        } else if (strcmp(argv[i], "--no-panel") == 0) {
            no_panel = 1;
        } else if (strcmp(argv[i], "--save") == 0 && i + 1 < argc) {
            save_path = argv[++i];
        } else if (strcmp(argv[i], "--no-buttons") == 0) {
            buttons_dev = NULL;
        }
    }

    gallery_list list;
    if (gallery_scan(dir, &list) != 0) {
        fprintf(stderr, "gallery: cannot read %s\n", dir);
        return 1;
    }
    if (list_only) {
        printf("%zu image(s) in %s\n", list.count, dir);
        for (size_t i = 0; i < list.count; i++) {
            printf("  %zu %s\n", i, gallery_basename(list.paths[i]));
        }
        return 0;
    }
    if (list.count == 0) {
        fprintf(stderr, "gallery: no .png in %s\n", dir);
        return 1;
    }

    uint8_t *frame = malloc(EPD_FRAME_BYTES);
    if (frame == NULL) {
        return 1;
    }
    /* index == count is the trailing "back" row, as in v1. */
    size_t sel = (shot >= 0) ? (size_t)shot : 0;
    if (sel >= list.count) {
        sel = list.count - 1;
    }

    if (!no_panel && einkdrv_pi_open() != 0) {
        fprintf(stderr, "gallery: panel unavailable\n");
        free(frame);
        return 2;
    }
    /* No white slate: the first paint is a full 4G scan anyway, and on a fresh
     * session the driver's baseline is all-black, so the whole image is a real
     * transition. boot() here cost 6 s AND left the controller in partial mode,
     * which is what made the first photo land as grey mush (measured). */
    char err[128];
    if (gallery_render(list.paths[sel], EPD_WIDTH, EPD_HEIGHT, frame, EPD_FRAME_BYTES,
                       err, sizeof(err)) != 0) {
        fprintf(stderr, "gallery: %s\n", err);
        einkdrv_pi_close();
        free(frame);
        return 2;
    }
    if (!no_panel && wave_boot) {
        /* slate to white on the 4G waveform, back to partial, then paint */
        if (einkdrv_pi_boot() != 0) {
            fprintf(stderr, "gallery: boot failed\n");
            einkdrv_pi_close();
            free(frame);
            return 2;
        }
        if (einkdrv_pi_display_partial(frame) != 0) {
            fprintf(stderr, "gallery: display failed\n");
            einkdrv_pi_close();
            free(frame);
            return 2;
        }
        goto first_paint_done;
    }
    if (!no_panel && wave_fast) {
        /* 1-bit content goes out on the partial waveform, the same one v1's
         * pic_display uses: the 4G LUT is for gray levels and under-drives
         * white (measured: white 50 with 4G vs 81 with the fast waveform). */
        if (einkdrv_pi_init_fast() != 0 || einkdrv_pi_display(frame) != 0) {
            fprintf(stderr, "gallery: fast paint failed\n");
            einkdrv_pi_close();
            free(frame);
            return 2;
        }
        goto first_paint_done;
    }
    /* First paint goes out on the 4G waveform: a photo is a full-screen change,
     * and the partial waveform leaves it at ~0.70 contrast instead of 0.82
     * (measured on the menu). Navigation below still uses the partial path. */
    if (!no_panel && einkdrv_pi_refresh_quality(frame) != 0) {
        fprintf(stderr, "gallery: display failed\n");
        einkdrv_pi_close();
        free(frame);
        return 2;
    }
first_paint_done:
    fprintf(stderr, "gallery: %zu/%zu %s\n", sel, list.count,
            gallery_basename(list.paths[sel]));

    if (save_path != NULL) { /* PBM of exactly what the glass was given */
        FILE *out = fopen(save_path, "wb");
        if (out != NULL) {
            fprintf(out, "P4\n%u %u\n", (unsigned)EPD_WIDTH, (unsigned)EPD_HEIGHT);
            fwrite(frame, 1, EPD_FRAME_BYTES, out);
            fclose(out);
        }
    }
    if (shot >= 0 || no_panel) { /* one frame, no input loop */
        if (!no_panel) {
            einkdrv_pi_close();
        }
        free(frame);
        return 0;
    }

    if (buttons_dev != NULL) {
        sam_callbacks cb = {.on_button = on_button, .on_info = on_info, .user = NULL};
        sam *s = sam_open(buttons_dev, 9600, &cb);
        if (s != NULL) {
            sam_start(s);
        } else {
            fprintf(stderr, "gallery: no buttons (%s)\n", buttons_dev);
        }
    }

    const long started = now_s();
    while (!atomic_load(&g_quit)) {
        const int key = atomic_exchange(&g_pending, 0);
        if (key == 0) {
            struct timespec tick = {.tv_sec = 0, .tv_nsec = 40 * 1000000L};
            nanosleep(&tick, NULL);
            if (timeout_s > 0 && now_s() - started >= timeout_s) {
                break;
            }
            continue;
        }
        if (key == 1) { /* up: wraps to the trailing "back" row */
            sel = (sel == 0) ? list.count : sel - 1;
        } else if (key == 2) { /* down */
            sel = (sel + 1) % (list.count + 1);
        } else if (key == 4) { /* select */
            if (sel >= list.count) { /* "back" row */
                break;
            }
            continue; /* selecting an image just keeps showing it */
        }
        if (sel >= list.count) {
            continue; /* the back row is not an image */
        }
        if (gallery_render(list.paths[sel], EPD_WIDTH, EPD_HEIGHT, frame,
                           EPD_FRAME_BYTES, err, sizeof(err)) == 0) {
            einkdrv_pi_display_partial(frame);
            fprintf(stderr, "gallery: %zu/%zu %s\n", sel, list.count,
                    gallery_basename(list.paths[sel]));
        } else {
            fprintf(stderr, "gallery: %s\n", err);
        }
    }

    einkdrv_pi_close();
    free(frame);
    return 0;
}
