#ifndef PANEL_BENCH_H
#define PANEL_BENCH_H

/* panel_bench.h — the panel measurement modes, separated from argument parsing.
 *
 * Every mode here answers one question about the glass:
 *   probe    which waveform is loaded (one timed display per init variant)
 *   quality  what a 4G redraw of the current frame costs
 *   single   one frame, the way the app shows it
 *   sweep    walk the selection with partial drives (ghosting test)
 *
 * They share a rendered frame and the panel session, not the command line, so
 * the CLI can grow flags without touching the measurements.
 */

#include <stddef.h>
#include <stdint.h>

#include "ui/gui/gui.h"

typedef struct panel_bench {
    const gui_menu_item *items;
    size_t count;
    size_t sel;
    const char *const *labels;
    uint8_t *packed;   /* EPD_FRAME_BYTES, scratch for the rendered frame */
    int fast;          /* full byte write on the fast waveform */
    int partial;       /* dirty-row skip path */
    int rearm;         /* re-init the partial waveform per sweep step */
    int repeat;        /* single-shot repeats */
    long dwell_ms;     /* sweep step spacing */
} panel_bench;

/* Render `sel` into b->packed. 0 on success. */
int panel_bench_render(panel_bench *b, size_t sel);

int panel_bench_probe(panel_bench *b);
int panel_bench_quality(panel_bench *b);
int panel_bench_single(panel_bench *b);
int panel_bench_sweep(panel_bench *b);

#endif /* PANEL_BENCH_H */
