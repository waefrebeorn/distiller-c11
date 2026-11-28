#ifndef DUMP_FRAME_OPTS_H
#define DUMP_FRAME_OPTS_H

/* dump_frame_opts.h — command line of the frame dumper.
 *
 * Split from dump_frame.c so the shorthands (-w/-h/-s/-o) and the "no labels
 * means this sample menu" rule can be read, and changed, without touching the
 * unpack/PGM code that turns the packed frame back into pixels.
 */

#include <stddef.h>

#define DUMP_FRAME_MAX_ITEMS 16

typedef struct {
    size_t width;  /* -w, default 240 */
    size_t height; /* -h, default 416 */
    size_t selected;
    const char *out_path; /* -o, .bin = packed bytes, else P5 PGM */
    const char *labels[DUMP_FRAME_MAX_ITEMS];
    size_t count;
} dump_frame_opts;

void dump_frame_opts_default(dump_frame_opts *o);

/* Parse argv; anything not a flag is a label. Clamps selected to the count. */
void dump_frame_opts_parse(dump_frame_opts *o, int argc, char **argv);

#endif /* DUMP_FRAME_OPTS_H */
