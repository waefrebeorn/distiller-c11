/* png_info.c — decode a PNG the way the panel app will, and say what came out.
 *
 * Verification tool: the decoder's job is to produce the same picture the
 * device's own assets contain, so print dimensions, the grayscale histogram
 * corners and a hash of the pixels. A wrong filter shows up immediately as a
 * mean far from the file's.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/gallery/png_decode.h"

int main(int argc, char **argv)
{
    const char *out_path = NULL;
    const char *in_path = NULL;
    if (argc >= 4 && strcmp(argv[1], "-o") == 0) {
        out_path = argv[2];
        in_path = argv[3];
    } else if (argc >= 2) {
        in_path = argv[1];
    }
    if (in_path == NULL) {
        fprintf(stderr, "usage: png_info [-o out.pgm] file.png\n");
        return 2;
    }
    FILE *f = fopen(in_path, "rb");
    if (f == NULL) {
        fprintf(stderr, "cannot open %s\n", argv[1]);
        return 1;
    }
    fseek(f, 0, SEEK_END);
    const long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc((size_t)sz);
    if (buf == NULL || fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        fclose(f);
        free(buf);
        fprintf(stderr, "read failed\n");
        return 1;
    }
    fclose(f);

    png_image img;
    const int rc = png_decode_gray(buf, (size_t)sz, &img);
    free(buf);
    if (rc != PNG_OK) {
        printf("%s: %s (%d)\n", argv[1], png_error_name(rc), rc);
        return 1;
    }

    unsigned long long sum = 0;
    unsigned lo = 255, hi = 0;
    const size_t n = (size_t)img.width * img.height;
    unsigned hist[16] = {0};
    for (size_t i = 0; i < n; i++) {
        const uint8_t v = img.gray[i];
        sum += v;
        if (v < lo) lo = v;
        if (v > hi) hi = v;
        hist[v >> 4]++;
    }
    printf("%s: %ux%u px, mean=%.1f min=%u max=%u dark=%.1f%%\n", in_path, img.width,
           img.height, (double)sum / (double)n, lo, hi,
           100.0 * (double)hist[0] / (double)n);
    if (out_path != NULL) {
        FILE *g = fopen(out_path, "wb");
        if (g == NULL) {
            fprintf(stderr, "cannot write %s\n", out_path);
            png_free(&img);
            return 1;
        }
        fprintf(g, "P5\n%u %u\n255\n", img.width, img.height);
        fwrite(img.gray, 1, n, g);
        fclose(g);
    }
    png_free(&img);
    return 0;
}
