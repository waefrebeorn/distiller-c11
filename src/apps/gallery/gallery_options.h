#ifndef GALLERY_OPTIONS_H
#define GALLERY_OPTIONS_H

/* gallery_options.h — the viewer's command line, parsed once, no side effects.
 *
 * Kept away from main() so that the panel code never contains argument
 * handling, and so a test can check parsing without a panel or a filesystem.
 * String fields point into argv; they live as long as main() does.
 */

typedef enum {
    GALLERY_WAVE_FAST = 0, /* partial waveform: correct for 1-bit content */
    GALLERY_WAVE_4G = 1,   /* 4G LUT: for gray experiments, under-drives white */
    GALLERY_WAVE_BOOT = 2  /* white slate on 4G, then partial */
} gallery_wave;

typedef struct {
    const char *dir;         /* folder to scan, default ./assets */
    const char *buttons_dev; /* SAM UART, NULL when --no-buttons */
    const char *save_path;   /* --save: PBM of the frame the glass got */
    int list_only;           /* --list: print, no panel */
    int shot;                /* --shot N: one frame then exit, -1 = interactive */
    int timeout_s;           /* --timeout S: leave on its own, 0 = never */
    int no_panel;            /* --no-panel: render only (host verification) */
    gallery_wave wave;       /* --wave-fast (default) / --wave-4g / --wave-boot */
} gallery_opts;

void gallery_opts_default(gallery_opts *o);

/* 0 on success, -1 on an unknown or incomplete option (caller prints usage). */
int gallery_opts_parse(gallery_opts *o, int argc, char **argv);

void gallery_opts_usage(void);

#endif /* GALLERY_OPTIONS_H */
