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
 *   panel_menu --boot          full init + white slate + partial, then render
 *   panel_menu -- [labels...]  custom labels (default = the v1 beta apps)
 *
 * Flags live in panel_menu_opts.c; the measurements live in panel_bench.c. This
 * file owns the panel session and nothing else.
 *
 * exit: 0 ok, 1 arg/alloc error, 2 panel error
 */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hw/einkdrv/einkdrv.h"
#include "hw/einkdrv/einkdrv_pi.h"
#include "pack/pack.h"
#include "panel_bench.h"
#include "panel_menu_opts.h"
#include "tool_time.h"
#include "ui/gui/gui.h"

int main(int argc, char **argv)
{
    panel_menu_opts o;
    panel_menu_opts_default(&o);
    panel_menu_opts_parse(&o, argc, argv);

    gui_menu_item items[PANEL_MENU_MAX_ITEMS];
    memset(items, 0, sizeof(items));
    for (size_t i = 0; i < o.count; i++) {
        snprintf(items[i].label, sizeof(items[i].label), "%s", o.labels[i]);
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
    if (o.boot) {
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
    } else if ((o.bench.fast ? einkdrv_pi_init_fast() : einkdrv_pi_init()) != 0) {
        fprintf(stderr, "einkdrv_pi_init failed\n");
        einkdrv_pi_close();
        free(packed);
        pack_free(p);
        return 2;
    }

    panel_bench b = o.bench;
    b.items = items;
    b.count = o.count;
    b.labels = o.labels;
    b.packed = packed;

    int rc;
    if (o.probe) {
        rc = panel_bench_probe(&b);
    } else if (o.quality) {
        rc = panel_bench_quality(&b);
    } else if (!o.sweep) {
        rc = panel_bench_single(&b);
    } else {
        rc = panel_bench_sweep(&b);
    }

    einkdrv_pi_close();
    free(packed);
    pack_free(p);
    return rc;
}
