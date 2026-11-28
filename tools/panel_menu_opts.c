/* panel_menu_opts.c — flag handling for the panel bench tool.
 *
 * The one rule worth stating: after a bare "--", every argument is a label even
 * if it starts with '-'. That is how "panel_menu -- --weird-label" works, and it
 * is the flag-then-payload convention the other tools in this directory follow.
 */

#include "panel_menu_opts.h"

#include <stdlib.h>
#include <string.h>

/* The v1 beta menu (Order #1 boot software), used when no labels are given. */
static const char *DEFAULT_ITEMS[] = {
    "WIFI_SETTING", "TINY_DIFFUSION", "EBOOK_HID", "CAMERA_PRINT",
    "GALLERY",      "GAME_ENGINE",    "SOUL",      "TRANSCRIPTION",
};

void panel_menu_opts_default(panel_menu_opts *o)
{
    if (o == NULL) {
        return;
    }
    memset(o, 0, sizeof(*o));
    o->bench.repeat = 1;
    o->bench.dwell_ms = 700;
    const size_t n = sizeof(DEFAULT_ITEMS) / sizeof(DEFAULT_ITEMS[0]);
    o->count = n;
    for (size_t i = 0; i < n; i++) {
        o->labels[i] = DEFAULT_ITEMS[i];
    }
}

void panel_menu_opts_parse(panel_menu_opts *o, int argc, char **argv)
{
    if (o == NULL || argv == NULL) {
        return;
    }
    int only_labels = 0;
    size_t n = 0;
    for (int i = 1; i < argc; i++) {
        if (!only_labels && strcmp(argv[i], "--") == 0) {
            only_labels = 1;
        } else if (!only_labels && strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            o->bench.sel = (size_t)atoi(argv[++i]);
        } else if (!only_labels && strcmp(argv[i], "--sweep") == 0) {
            o->sweep = 1;
        } else if (!only_labels && strcmp(argv[i], "--fast") == 0) {
            o->bench.fast = 1;
        } else if (!only_labels && strcmp(argv[i], "--partial") == 0) {
            o->bench.partial = 1;
        } else if (!only_labels && strcmp(argv[i], "--probe") == 0) {
            o->probe = 1;
        } else if (!only_labels && strcmp(argv[i], "--boot") == 0) {
            o->boot = 1;
        } else if (!only_labels && strcmp(argv[i], "--quality") == 0) {
            o->quality = 1;
        } else if (!only_labels && strcmp(argv[i], "--rearm") == 0) {
            o->bench.rearm = 1;
        } else if (!only_labels && strcmp(argv[i], "-r") == 0 && i + 1 < argc) {
            o->bench.repeat = atoi(argv[++i]);
            if (o->bench.repeat < 1) {
                o->bench.repeat = 1;
            }
        } else if (!only_labels && strcmp(argv[i], "-d") == 0 && i + 1 < argc) {
            o->bench.dwell_ms = atol(argv[++i]);
        } else if (n < PANEL_MENU_MAX_ITEMS) {
            o->labels[n++] = argv[i];
        }
    }
    if (n > 0) {
        o->count = n;
    }
    if (o->bench.sel >= o->count) {
        o->bench.sel = o->count - 1;
    }
}
