/* dump_frame_opts.c — flags and the sample menu for the frame dumper. */

#include "dump_frame_opts.h"

#include <stdlib.h>
#include <string.h>

static const char *SAMPLE_MENU[] = {"Clock", "Weather", "Notes", "AI Chat",
                                    "Settings"};

void dump_frame_opts_default(dump_frame_opts *o)
{
    if (o == NULL) {
        return;
    }
    memset(o, 0, sizeof(*o));
    o->width = 240;
    o->height = 416;
    o->out_path = "frame.pgm";
    const size_t n = sizeof(SAMPLE_MENU) / sizeof(SAMPLE_MENU[0]);
    o->count = n;
    for (size_t i = 0; i < n; i++) {
        o->labels[i] = SAMPLE_MENU[i];
    }
}

void dump_frame_opts_parse(dump_frame_opts *o, int argc, char **argv)
{
    if (o == NULL || argv == NULL) {
        return;
    }
    size_t n = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-w") == 0 && i + 1 < argc) {
            o->width = (size_t)atoi(argv[++i]);
        } else if (strcmp(argv[i], "-h") == 0 && i + 1 < argc) {
            o->height = (size_t)atoi(argv[++i]);
        } else if (strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            o->selected = (size_t)atoi(argv[++i]);
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            o->out_path = argv[++i];
        } else if (n < DUMP_FRAME_MAX_ITEMS) {
            o->labels[n++] = argv[i];
        }
    }
    if (n > 0) {
        o->count = n;
    }
    if (o->selected >= o->count) {
        o->selected = o->count - 1;
    }
}
