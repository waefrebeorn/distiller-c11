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
 *   panel_menu --probe         time one display per waveform (which LUT is in?)
 *   panel_menu --quality       redraw the frame on the 4G waveform (contrast)
 *   panel_menu -- [labels...]  custom labels (default = the v1 beta apps)
 *
 * The measurements live in panel_bench.c; this file parses the command line and
 * owns the panel session.
 *
 * exit: 0 ok, 1 arg/alloc error, 2 panel error
 */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/gui/gui.h"
#include "pack/pack.h"
#include "hw/einkdrv/einkdrv.h"
#include "hw/einkdrv/einkdrv_pi.h"
#include "panel_bench.h"
#include "tool_time.h"

#define MAX_ITEMS 16

/* The v1 beta menu (Order #1 boot software), used when no labels are given. */
static const char *DEFAULT_ITEMS[] = {
    "WIFI_SETTING",  "TINY_DIFFUSION", "EBOOK_HID", "CAMERA_PRINT",
    "GALLERY",       "GAME_ENGINE",    "SOUL",      "TRANSCRIPTION",
};

int main(int argc, char **argv)
{
    panel_bench b;
    memset(&b, 0, sizeof(b));
    b.repeat = 1;
    b.dwell_ms = 700;
    int sweep = 0;
    int probe = 0;
    int boot = 0;
    int quality = 0;
    const char *labels[MAX_ITEMS];
    size_t n = 0;
    int only_labels = 0;

    for (int i = 1; i < argc; i++) {
        if (!only_labels && strcmp(argv[i], "--") == 0) {
            only_labels = 1;
        } else if (!only_labels && strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            b.sel = (size_t)atoi(argv[++i]);
        } else if (!only_labels && strcmp(argv[i], "--sweep") == 0) {
            sweep = 1;
        } else if (!only_labels && strcmp(argv[i], "--fast") == 0) {
            b.fast = 1;
        } else if (!only_labels && strcmp(argv[i], "--partial") == 0) {
            b.partial = 1;
        } else if (!only_labels && strcmp(argv[i], "--probe") == 0) {
            probe = 1;
        } else if (!only_labels && strcmp(argv[i], "--boot") == 0) {
            boot = 1;
        } else if (!only_labels && strcmp(argv[i], "--quality") == 0) {
            quality = 1;
        } else if (!only_labels && strcmp(argv[i], "--rearm") == 0) {
            b.rearm = 1;
        } else if (!only_labels && strcmp(argv[i], "-r") == 0 && i + 1 < argc) {
            b.repeat = atoi(argv[++i]);
            if (b.repeat < 1) {
                b.repeat = 1;
            }
        } else if (!only_labels && strcmp(argv[i], "-d") == 0 && i + 1 < argc) {
            b.dwell_ms = atol(argv[++i]);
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
    if (b.sel >= n) {
        b.sel = n - 1;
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
        const long tb = tool_now_ms();
        if (einkdrv_pi_boot() != 0) {
            fprintf(stderr, "einkdrv_pi_boot failed\n");
            einkdrv_pi_close();
            free(packed);
            pack_free(p);
            return 2;
        }
        printf("boot (full init + white refresh + partial): %ld ms\n",
               tool_now_ms() - tb);
    } else if ((b.fast ? einkdrv_pi_init_fast() : einkdrv_pi_init()) != 0) {
        fprintf(stderr, "einkdrv_pi_init failed\n");
        einkdrv_pi_close();
        free(packed);
        pack_free(p);
        return 2;
    }

    b.items = items;
    b.count = n;
    b.labels = labels;
    b.packed = packed;

    int rc;
    if (probe) {
        rc = panel_bench_probe(&b);
    } else if (quality) {
        rc = panel_bench_quality(&b);
    } else if (!sweep) {
        rc = panel_bench_single(&b);
    } else {
        rc = panel_bench_sweep(&b);
    }

    einkdrv_pi_close();
    free(packed);
    pack_free(p);
    return rc;
}
