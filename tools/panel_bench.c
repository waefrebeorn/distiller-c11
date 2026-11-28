/* panel_bench.c — the four measurement modes, moved out of panel_menu's main().
 *
 * Behaviour is byte-for-byte what it was when these blocks lived in main: same
 * init sequence, same prints, same order. The only change is that the state
 * travels in a panel_bench instead of living in main's locals.
 */

#define _POSIX_C_SOURCE 200809L

#include "panel_bench.h"

#include <stdio.h>
#include <string.h>

#include "pack/pack.h"
#include "hw/einkdrv/einkdrv.h"
#include "hw/einkdrv/einkdrv_pi.h"
#include "tool_time.h"

int panel_bench_render(panel_bench *b, size_t sel)
{
    if (b == NULL || b->items == NULL || b->packed == NULL) {
        return -1;
    }
    gui_shell *g = gui_shell_create(EPD_WIDTH, EPD_HEIGHT);
    if (g == NULL) {
        return -1;
    }
    if (gui_shell_set_menu(g, b->items, b->count) != 0) {
        gui_shell_free(g);
        return -1;
    }
    for (size_t i = 0; i < sel; i++) {
        gui_shell_navigate(g, 1);
    }
    int rc = gui_shell_render(g, b->packed);
    gui_shell_free(g);
    return rc;
}

int panel_bench_probe(panel_bench *b)
{
    /* Which waveform is actually in the controller? Time one display after each
     * init variant; the 4G scan is ~5.8 s, the partial waveform is the ~0.5 s
     * path v1 uses. */
    if (panel_bench_render(b, b->sel) != 0) {
        return 2;
    }
    gui_menu_item *items = (gui_menu_item *)(uintptr_t)b->items; /* label toggle */
    struct {
        const char *name;
        int (*init_fn)(void);
    } seq[] = {
        {"init_fast", einkdrv_pi_init_fast},
        {"init (4G)", einkdrv_pi_init},
        {"init_fast", einkdrv_pi_init_fast},
        {"init_fast", einkdrv_pi_init_fast},
    };
    for (size_t k = 0; k < sizeof(seq) / sizeof(seq[0]); k++) {
        if (seq[k].init_fn() != 0) {
            return 2;
        }
        /* toggle a row so the frame is never identical */
        items[0].label[0] = (items[0].label[0] == 'A') ? 'B' : 'A';
        if (panel_bench_render(b, b->sel) != 0) {
            return 2;
        }
        const long t0 = tool_now_ms();
        if (einkdrv_pi_display(b->packed) != 0) {
            return 2;
        }
        printf("%-10s -> display %ld ms\n", seq[k].name, tool_now_ms() - t0);
        fflush(stdout);
    }
    return 0;
}

int panel_bench_quality(panel_bench *b)
{
    if (panel_bench_render(b, b->sel) != 0) {
        return 2;
    }
    const long t0 = tool_now_ms();
    if (einkdrv_pi_refresh_quality(b->packed) != 0) {
        fprintf(stderr, "quality refresh failed\n");
        return 2;
    }
    printf("quality refresh (%s): %ld ms\n", b->labels[b->sel], tool_now_ms() - t0);
    return 0;
}

int panel_bench_single(panel_bench *b)
{
    int disp;
    if (panel_bench_render(b, b->sel) != 0) {
        disp = -1;
    } else if (b->fast || b->partial) {
        disp = 0;
        for (int k = 0; k < b->repeat && disp == 0; k++) {
            disp = b->partial ? einkdrv_pi_display_partial(b->packed)
                              : einkdrv_pi_display(b->packed);
            if (disp == 0 && k + 1 < b->repeat) {
                tool_sleep_ms(400);
            }
        }
    } else {
        disp = einkdrv_pi_white_refresh() == 0 ? einkdrv_pi_display(b->packed) : -1;
    }
    if (disp != 0) {
        fprintf(stderr, "render/display failed\n");
        return 2;
    }
    printf("displayed %zu items, selected %zu (%s)\n", b->count, b->sel,
           b->labels[b->sel]);
    return 0;
}

int panel_bench_sweep(panel_bench *b)
{
    /* clean baseline, then one partial refresh per row */
    if (einkdrv_pi_white_refresh() != 0) {
        fprintf(stderr, "white refresh failed\n");
        return 2;
    }
    for (size_t i = 0; i < b->count; i++) {
        if (panel_bench_render(b, i) != 0) {
            fprintf(stderr, "render failed at %zu\n", i);
            return 2;
        }
        const long t0 = tool_now_ms();
        if (b->rearm) {
            einkdrv_pi_init_fast(); /* re-arm the partial waveform per frame */
        }
        const int drc = b->fast ? einkdrv_pi_display(b->packed)
                                : einkdrv_pi_display_partial(b->packed);
        const long dt = tool_now_ms() - t0;
        if (drc != 0) {
            fprintf(stderr, "partial failed at %zu\n", i);
            return 2;
        }
        printf("step %zu/%zu %-14s refresh %ldms\n", i + 1, b->count, b->labels[i], dt);
        fflush(stdout);
        tool_sleep_ms(b->dwell_ms);
    }
    return 0;
}
