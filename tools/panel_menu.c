/* panel_menu.c — render the Distiller menu straight to the v1 panel in C11.
 *
 * No Python, no PIL, no SDK: gui_shell_render() -> 12480-byte packed frame ->
 * einkdrv_pi_display(). This is the deployment path for the C11 screen work on
 * the physical 240x416 UC8253 panel.
 *
 * usage:
 *   panel_menu                 render at selection 0, full refresh, exit
 *   panel_menu -s N            render with item N selected
 *   panel_menu --sweep         white refresh, then walk the selection through
 *                              every row with PARTIAL refreshes (ghosting test)
 *   panel_menu --sweep -d 800  same, 800 ms between steps
 *   panel_menu -- [labels...]  custom labels (default = the v1 beta apps)
 *
 * exit: 0 ok, 1 arg/alloc error, 2 panel error
 */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ui/gui/gui.h"
#include "pack/pack.h"
#include "hw/einkdrv/einkdrv.h"
#include "hw/einkdrv/einkdrv_pi.h"

#define MAX_ITEMS 16

static long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

static void msleep(long ms)
{
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

/* The v1 beta menu (Order #1 boot software), used when no labels are given. */
static const char *DEFAULT_ITEMS[] = {
    "WIFI_SETTING",  "TINY_DIFFUSION", "EBOOK_HID", "CAMERA_PRINT",
    "GALLERY",       "GAME_ENGINE",    "SOUL",      "TRANSCRIPTION",
};

static int render(const gui_menu_item *items, size_t n, size_t sel,
                  uint8_t *packed)
{
    gui_shell *g = gui_shell_create(EPD_WIDTH, EPD_HEIGHT);
    if (g == NULL) {
        return -1;
    }
    if (gui_shell_set_menu(g, items, n) != 0) {
        gui_shell_free(g);
        return -1;
    }
    for (size_t i = 0; i < sel; i++) {
        gui_shell_navigate(g, 1);
    }
    int rc = gui_shell_render(g, packed);
    gui_shell_free(g);
    return rc;
}

int main(int argc, char **argv)
{
    size_t sel = 0;
    int sweep = 0;
    int fast = 0;
    int partial = 0;
    int probe = 0;
    int boot = 0;
    int rearm = 0;
    int quality = 0;
    int repeat = 1;
    long dwell = 700;
    const char *labels[MAX_ITEMS];
    size_t n = 0;
    int only_labels = 0;

    for (int i = 1; i < argc; i++) {
        if (!only_labels && strcmp(argv[i], "--") == 0) {
            only_labels = 1;
        } else if (!only_labels && strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            sel = (size_t)atoi(argv[++i]);
        } else if (!only_labels && strcmp(argv[i], "--sweep") == 0) {
            sweep = 1;
        } else if (!only_labels && strcmp(argv[i], "--fast") == 0) {
            fast = 1;
        } else if (!only_labels && strcmp(argv[i], "--partial") == 0) {
            partial = 1;
        } else if (!only_labels && strcmp(argv[i], "--probe") == 0) {
            probe = 1;
        } else if (!only_labels && strcmp(argv[i], "--boot") == 0) {
            boot = 1;
        } else if (!only_labels && strcmp(argv[i], "--quality") == 0) {
            quality = 1;
        } else if (!only_labels && strcmp(argv[i], "--rearm") == 0) {
            rearm = 1;

        } else if (!only_labels && strcmp(argv[i], "-r") == 0 && i + 1 < argc) {
            repeat = atoi(argv[++i]);
            if (repeat < 1) repeat = 1;
        } else if (!only_labels && strcmp(argv[i], "-d") == 0 && i + 1 < argc) {
            dwell = atol(argv[++i]);
        } else if (n < MAX_ITEMS) {
            labels[n++] = argv[i];
        }
    }
    if (n == 0) {
        n = sizeof(DEFAULT_ITEMS) / sizeof(DEFAULT_ITEMS[0]);
        for (size_t i = 0; i < n; i++) {
            labels[i] = DEFAULT_ITEMS[i];
        }
    }
    if (sel >= n) {
        sel = n - 1;
    }

    gui_menu_item items[MAX_ITEMS];
    memset(items, 0, sizeof(items));
    for (size_t i = 0; i < n; i++) {
        snprintf(items[i].label, sizeof(items[i].label), "%s", labels[i]);
        snprintf(items[i].app_id, sizeof(items[i].app_id), "app%zu", i);
    }

    pack_ctx *p = pack_create(EPD_WIDTH, EPD_HEIGHT);
    if (p == NULL) {
        fprintf(stderr, "pack_create failed\n");
        return 1;
    }
    if (pack_size(p) != EPD_FRAME_BYTES) {
        fprintf(stderr, "frame size %zu != %d\n", pack_size(p), EPD_FRAME_BYTES);
        pack_free(p);
        return 1;
    }
    uint8_t *packed = malloc(EPD_FRAME_BYTES);
    if (packed == NULL) {
        pack_free(p);
        fprintf(stderr, "alloc failed\n");
        return 1;
    }

    if (einkdrv_pi_open() != 0) {
        fprintf(stderr, "einkdrv_pi_open failed\n");
        free(packed);
        pack_free(p);
        return 2;
    }
    if (boot) {
        const long tb = now_ms();
        if (einkdrv_pi_boot() != 0) {
            fprintf(stderr, "einkdrv_pi_boot failed\n");
            einkdrv_pi_close();
            free(packed);
            pack_free(p);
            return 2;
        }
        printf("boot (full init + white refresh + partial): %ld ms\n", now_ms() - tb);
    } else if ((fast ? einkdrv_pi_init_fast() : einkdrv_pi_init()) != 0) {
        fprintf(stderr, "einkdrv_pi_init failed\n");
        einkdrv_pi_close();
        free(packed);
        pack_free(p);
        return 2;
    }

    int rc = 0;
    if (probe) {
        /* Which waveform is actually in the controller? Time one display after
         * each init variant; the 4G scan is ~5.8 s, the partial waveform is
         * the ~0.5 s path v1 uses. */
        if (render(items, n, sel, packed) != 0) {
            rc = 2;
        }
        struct { const char *name; int (*init_fn)(void); } seq[] = {
            {"init_fast", einkdrv_pi_init_fast},
            {"init (4G)", einkdrv_pi_init},
            {"init_fast", einkdrv_pi_init_fast},
            {"init_fast", einkdrv_pi_init_fast},
        };
        for (size_t k = 0; k < sizeof(seq) / sizeof(seq[0]) && rc == 0; k++) {
            if (seq[k].init_fn() != 0) { rc = 2; break; }
            /* toggle a row so the frame is never identical */
            items[0].label[0] = (items[0].label[0] == 'A') ? 'B' : 'A';
            if (render(items, n, sel, packed) != 0) { rc = 2; break; }
            const long t0 = now_ms();
            if (einkdrv_pi_display(packed) != 0) { rc = 2; break; }
            printf("%-10s -> display %ld ms\n", seq[k].name, now_ms() - t0);
            fflush(stdout);
        }
    } else if (quality) {
        /* Partial-only residue first (if a base exists), then the 4G redraw of
         * the same content: the "full" half of the refresh trade. */
        if (render(items, n, sel, packed) != 0) {
            rc = 2;
        } else {
            const long t0 = now_ms();
            if (einkdrv_pi_refresh_quality(packed) != 0) {
                fprintf(stderr, "quality refresh failed\n");
                rc = 2;
            } else {
                printf("quality refresh (%s): %ld ms\n", labels[sel], now_ms() - t0);
            }
        }
    } else if (!sweep) {
        int disp;
        if (render(items, n, sel, packed) != 0) {
            disp = -1;
        } else if (fast || partial) {
            disp = 0;
            for (int k = 0; k < repeat && disp == 0; k++) {
                disp = partial ? einkdrv_pi_display_partial(packed)
                               : einkdrv_pi_display(packed);
                if (disp == 0 && k + 1 < repeat) msleep(400);
            }
        } else {
            disp = einkdrv_pi_white_refresh() == 0 ? einkdrv_pi_display(packed) : -1;
        }
        if (disp != 0) {
            fprintf(stderr, "render/display failed\n");
            rc = 2;
        } else {
            printf("displayed %zu items, selected %zu (%s)\n", n, sel,
                   labels[sel]);
        }
    } else {
        /* clean baseline, then one partial refresh per row */
        if (einkdrv_pi_white_refresh() != 0) {
            fprintf(stderr, "white refresh failed\n");
            rc = 2;
        }
        for (size_t i = 0; rc == 0 && i < n; i++) {
            if (render(items, n, i, packed) != 0) {
                fprintf(stderr, "render failed at %zu\n", i);
                rc = 2;
                break;
            }
            const long t0 = now_ms();
            if (rearm) {
                einkdrv_pi_init_fast(); /* re-arm the partial waveform per frame */
            }
            const int drc = fast ? einkdrv_pi_display(packed)
                                 : einkdrv_pi_display_partial(packed);
            const long dt = now_ms() - t0;
            if (drc != 0) {
                fprintf(stderr, "partial failed at %zu\n", i);
                rc = 2;
                break;
            }
            printf("step %zu/%zu %-14s refresh %ldms\n", i + 1, n, labels[i], dt);
            fflush(stdout);
            msleep(dwell);
        }
    }

    einkdrv_pi_close();
    free(packed);
    pack_free(p);
    return rc;
}
