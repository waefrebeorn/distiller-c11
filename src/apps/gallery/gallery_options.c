/* gallery_options.c — argv to gallery_opts. No I/O, no globals. */

#include "gallery_options.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void gallery_opts_default(gallery_opts *o)
{
    if (o == NULL) {
        return;
    }
    o->dir = "./assets";
    o->buttons_dev = "/dev/ttyAMA3";
    o->save_path = NULL;
    o->list_only = 0;
    o->shot = -1;
    o->timeout_s = 0;
    o->no_panel = 0;
    /* Fast is correct here because the driver loads the baseline the previous
     * session recorded (einkdrv_baseline.c) — measured: a partial first paint with
     * a known baseline puts the photo up in ~0.6 s instead of ~6 s, and without one
     * it left the menu's page on the glass. gallery_present() checks that and
     * falls back to the slate, so this default is safe in both worlds. */
    o->wave = GALLERY_WAVE_FAST;
}

void gallery_opts_usage(void)
{
    fprintf(stderr,
            "usage: gallery [--dir PATH] [--list] [--shot N] [--timeout S]\n"
            "               [--buttons DEV | --no-buttons] [--no-panel]\n"
            "               [--save FILE.pbm] [--wave-fast | --wave-4g | --wave-boot]\n");
}

int gallery_opts_parse(gallery_opts *o, int argc, char **argv)
{
    if (o == NULL || argv == NULL) {
        return -1;
    }
    gallery_opts_default(o);
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "--dir") == 0 && i + 1 < argc) {
            o->dir = argv[++i];
        } else if (strcmp(a, "--list") == 0) {
            o->list_only = 1;
        } else if (strcmp(a, "--shot") == 0 && i + 1 < argc) {
            o->shot = atoi(argv[++i]);
        } else if (strcmp(a, "--timeout") == 0 && i + 1 < argc) {
            o->timeout_s = atoi(argv[++i]);
        } else if (strcmp(a, "--buttons") == 0 && i + 1 < argc) {
            o->buttons_dev = argv[++i];
        } else if (strcmp(a, "--no-buttons") == 0) {
            o->buttons_dev = NULL;
        } else if (strcmp(a, "--no-panel") == 0) {
            o->no_panel = 1;
        } else if (strcmp(a, "--save") == 0 && i + 1 < argc) {
            o->save_path = argv[++i];
        } else if (strcmp(a, "--wave-fast") == 0) {
            o->wave = GALLERY_WAVE_FAST;
        } else if (strcmp(a, "--wave-4g") == 0) {
            o->wave = GALLERY_WAVE_4G;
        } else if (strcmp(a, "--wave-boot") == 0) {
            o->wave = GALLERY_WAVE_BOOT;
        } else {
            fprintf(stderr, "gallery: unknown option %s\n", a);
            return -1;
        }
    }
    return 0;
}
