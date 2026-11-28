/* dump_frame.c — render the GUI menu to a packed framebuffer and dump it as PGM.
 *
 * The framebuffer is ground truth: this is the exact 1-bit stream handed to
 * einkdrv (30 bytes/row, MSB = leftmost pixel for 240 px). The webcam only
 * tells us how the physical panel rendered it.
 *
 * build (host, no panel needed):
 *   gcc -std=c11 -O2 -Wall -Wextra -Isrc -Itools -o build-native/dump_frame.exe \
 *       tools/dump_frame.c tools/dump_frame_opts.c src/ui/gui/gui_render.c \
 *       src/ui/gui/gui_row.c src/ui/gui/gui_header.c src/ui/gui/gui_core.c \
 *       src/ui/gui/gui_status.c src/compose/compose_core.c \
 *       src/compose/compose_text.c src/compose/compose_font.c \
 *       src/compose/compose_draw.c src/compose/compose_bitmap.c \
 *       src/dither/dither.c src/pack/pack.c
 *
 * usage: dump_frame [-w 240] [-h 416] [-s selected] [-o out.pgm|out.bin] [label...]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dump_frame_opts.h"
#include "pack/pack.h"
#include "ui/gui/gui.h"

int main(int argc, char **argv)
{
    dump_frame_opts o;
    dump_frame_opts_default(&o);
    dump_frame_opts_parse(&o, argc, argv);

    const size_t w = o.width, h = o.height, selected = o.selected;

    gui_menu_item items[DUMP_FRAME_MAX_ITEMS];
    memset(items, 0, sizeof(items));
    for (size_t i = 0; i < o.count; i++) {
        snprintf(items[i].label, sizeof(items[i].label), "%s", o.labels[i]);
        snprintf(items[i].app_id, sizeof(items[i].app_id), "app%zu", i);
        items[i].selected = (i == selected) ? 1 : 0;
    }

    gui_shell *g = gui_shell_create(w, h);
    if (g == NULL) {
        fprintf(stderr, "gui_shell_create failed\n");
        return 1;
    }
    if (gui_shell_set_menu(g, items, o.count) != 0) {
        fprintf(stderr, "set_menu failed\n");
        gui_shell_free(g);
        return 1;
    }
    for (size_t i = 0; i < selected; i++) {
        gui_shell_navigate(g, 1);
    }

    pack_ctx *p = pack_create(w, h);
    if (p == NULL) {
        fprintf(stderr, "pack_create failed\n");
        gui_shell_free(g);
        return 1;
    }
    const size_t psz = pack_size(p);
    unsigned char *packed = malloc(psz);
    unsigned char *gray = malloc(w * h);
    if (packed == NULL || gray == NULL) {
        fprintf(stderr, "alloc failed\n");
        free(packed);
        free(gray);
        pack_free(p);
        gui_shell_free(g);
        return 1;
    }
    if (gui_shell_render(g, packed) != 0) {
        fprintf(stderr, "render failed\n");
        free(packed);
        free(gray);
        pack_free(p);
        gui_shell_free(g);
        return 1;
    }

    /* unpack: MSB = leftmost pixel, and in the panel RAM a 1 bit = WHITE
     * (0x13 new-data: 1 = white, 0 = black — same convention PIL "1" mode
     * uses for the v1 truth). */
    const size_t row_bytes = pack_row_bytes(p);
    size_t black = 0;
    for (size_t y = 0; y < h; y++) {
        for (size_t x = 0; x < w; x++) {
            int bit = (packed[y * row_bytes + x / 8] >> (7 - (x % 8))) & 1;
            gray[y * w + x] = bit ? 255 : 0;
            black += (size_t)(bit ? 0 : 1);
        }
    }

    const size_t olen = strlen(o.out_path);
    if (olen > 4 && strcmp(o.out_path + olen - 4, ".bin") == 0) {
        FILE *bf = fopen(o.out_path, "wb");
        if (bf != NULL) {
            fwrite(packed, 1, psz, bf);
            fclose(bf);
            printf("wrote %s (%zu packed bytes)\n", o.out_path, psz);
        }
        free(packed);
        free(gray);
        pack_free(p);
        gui_shell_free(g);
        return 0;
    }
    FILE *f = fopen(o.out_path, "wb");
    if (f == NULL) {
        fprintf(stderr, "cannot open %s\n", o.out_path);
        free(packed);
        free(gray);
        pack_free(p);
        gui_shell_free(g);
        return 1;
    }
    fprintf(f, "P5\n%zu %zu\n255\n", w, h);
    fwrite(gray, 1, w * h, f);
    fclose(f);

    printf("frame: %zux%zu, packed %zu bytes (%zu B/row)\n", w, h, psz, row_bytes);
    printf("black px: %zu / %zu (%.2f%%)\n", black, w * h,
           100.0 * (double)black / (double)(w * h));
    printf("selected: %zu (%s)\n", selected, o.labels[selected]);
    printf("wrote %s\n", o.out_path);

    /* corner check: panel should be white at all four corners for a clean menu */
    printf("corners(tl,tr,bl,br): %d %d %d %d (1=black)\n",
           gray[0] == 0, gray[w - 1] == 0,
           gray[(h - 1) * w] == 0, gray[(h - 1) * w + w - 1] == 0);

    free(packed);
    free(gray);
    pack_free(p);
    gui_shell_free(g);
    return 0;
}
