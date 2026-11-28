/* dump_frame.c — render the GUI menu to a packed framebuffer and dump it as PGM.
 *
 * The framebuffer is ground truth: this is the exact 1-bit stream handed to
 * einkdrv (30 bytes/row, MSB = leftmost pixel for 240 px). The webcam only
 * tells us how the physical panel rendered it.
 *
 * build (host, no panel needed):
 *   gcc -std=c11 -O2 -Wall -Wextra -Isrc -o build-native/dump_frame.exe \
 *       tools/dump_frame.c src/ui/gui/gui.c src/compose/compose.c \
 *       src/dither/dither.c src/pack/pack.c
 *
 * usage: dump_frame [-w 240] [-h 416] [-s selected] [-o out.pgm] [label...]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/gui/gui.h"
#include "pack/pack.h"

#define MAX_ITEMS 16

static unsigned char *read_pgm_free = NULL;

int main(int argc, char **argv)
{
    size_t w = 240, h = 416;
    size_t selected = 0;
    const char *out_path = "frame.pgm";
    const char *labels[MAX_ITEMS];
    size_t n = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-w") == 0 && i + 1 < argc) {
            w = (size_t)atoi(argv[++i]);
        } else if (strcmp(argv[i], "-h") == 0 && i + 1 < argc) {
            h = (size_t)atoi(argv[++i]);
        } else if (strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            selected = (size_t)atoi(argv[++i]);
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else if (n < MAX_ITEMS) {
            labels[n++] = argv[i];
        }
    }
    if (n == 0) {
        labels[n++] = "Clock";
        labels[n++] = "Weather";
        labels[n++] = "Notes";
        labels[n++] = "AI Chat";
        labels[n++] = "Settings";
    }
    if (selected >= n) {
        selected = n - 1;
    }

    gui_menu_item items[MAX_ITEMS];
    memset(items, 0, sizeof(items));
    for (size_t i = 0; i < n; i++) {
        snprintf(items[i].label, sizeof(items[i].label), "%s", labels[i]);
        snprintf(items[i].app_id, sizeof(items[i].app_id), "app%zu", i);
        items[i].selected = (i == selected) ? 1 : 0;
    }

    gui_shell *g = gui_shell_create(w, h);
    if (g == NULL) {
        fprintf(stderr, "gui_shell_create failed\n");
        return 1;
    }
    if (gui_shell_set_menu(g, items, n) != 0) {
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
    size_t psz = pack_size(p);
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
    size_t row_bytes = pack_row_bytes(p);
    size_t black = 0;
    for (size_t y = 0; y < h; y++) {
        for (size_t x = 0; x < w; x++) {
            int bit = (packed[y * row_bytes + x / 8] >> (7 - (x % 8))) & 1;
            gray[y * w + x] = bit ? 255 : 0;
            black += (size_t)(bit ? 0 : 1);
        }
    }

    size_t olen = strlen(out_path);
    if (olen > 4 && strcmp(out_path + olen - 4, ".bin") == 0) {
        FILE *bf = fopen(out_path, "wb");
        if (bf != NULL) {
            fwrite(packed, 1, psz, bf);
            fclose(bf);
            printf("wrote %s (%zu packed bytes)\n", out_path, psz);
        }
        free(packed);
        free(gray);
        pack_free(p);
        gui_shell_free(g);
        return 0;
    }
    FILE *f = fopen(out_path, "wb");
    if (f == NULL) {
        fprintf(stderr, "cannot open %s\n", out_path);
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
    printf("selected: %zu (%s)\n", selected, labels[selected]);
    printf("wrote %s\n", out_path);

    /* corner check: panel should be white at all four corners for a clean menu */
    printf("corners(tl,tr,bl,br): %d %d %d %d (1=black)\n",
           gray[0] == 0, gray[w - 1] == 0,
           gray[(h - 1) * w] == 0, gray[(h - 1) * w + w - 1] == 0);

    free(packed);
    free(gray);
    pack_free(p);
    gui_shell_free(g);
    (void)read_pgm_free;
    return 0;
}
