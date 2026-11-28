#ifndef PANEL_MENU_OPTS_H
#define PANEL_MENU_OPTS_H

/* panel_menu_opts.h — the command line of the panel bench tool.
 *
 * Split out of panel_menu.c so that flag handling (which has the odd rule that
 * everything after "--" is a label, even if it looks like a flag) is separate
 * from owning the panel. No panel, no SPI: this compiles and can be exercised on
 * any host.
 */

#include <stddef.h>

#include "panel_bench.h"

#define PANEL_MENU_MAX_ITEMS 16

typedef struct {
    panel_bench bench; /* sel, fast, partial, repeat, dwell_ms, rearm */
    const char *labels[PANEL_MENU_MAX_ITEMS];
    size_t count;
    int sweep;   /* --sweep  */
    int probe;   /* --probe  */
    int boot;    /* --boot   */
    int quality; /* --quality */
} panel_menu_opts;

/* Defaults: the v1 beta menu, selection 0, one repeat, 700 ms dwell. */
void panel_menu_opts_default(panel_menu_opts *o);

/* Parse argv. Everything after "--" is a label. Unknown flags are ignored. */
void panel_menu_opts_parse(panel_menu_opts *o, int argc, char **argv);

#endif /* PANEL_MENU_OPTS_H */
