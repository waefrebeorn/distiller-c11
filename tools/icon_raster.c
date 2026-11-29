/* icon_raster.c — the rules for turning a pictogram into 16-24 px of 1-bit ink.
 *
 * Two of those rules were learned by rendering the output and looking at it, so they
 * are written down here rather than in a commit message:
 *
 *   polarity   from the *border* of the picture, not its average. Several of the
 *              device's icons are mostly a dark filled shape (the llama, the gamepad);
 *              a whole-image mean calls those "dark page" and inverts them into solid
 *              blocks.
 *   threshold  between the picture's own darkest and lightest coverage, not at a fixed
 *              50%: at 16 px a fixed cut turned thin strokes into blobs.
 */

#include "icon_raster.h"

#include <stdio.h>
#include <stdlib.h>

#include "apps/gallery/png_decode.h"

int icon_gray_load(const char *path, icon_gray *out)
{
    if (path == NULL || out == NULL) {
        return -1;
    }
    out->width = 0;
    out->height = 0;
    out->pixels = NULL;
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return -1;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return -1;
    }
    const long n = ftell(f);
    if (n <= 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return -1;
    }
    unsigned char *buf = malloc((size_t)n);
    if (buf == NULL || fread(buf, 1, (size_t)n, f) != (size_t)n) {
        free(buf);
        fclose(f);
        return -1;
    }
    fclose(f);

    png_image img;
    const int rc = png_decode_gray(buf, (size_t)n, &img);
    free(buf);
    if (rc != PNG_OK) {
        return -1;
    }
    out->width = img.width;
    out->height = img.height;
    out->pixels = img.gray; /* ownership moves to the caller */
    return 0;
}

void icon_gray_free(icon_gray *img)
{
    if (img == NULL) {
        return;
    }
    free(img->pixels);
    img->pixels = NULL;
    img->width = 0;
    img->height = 0;
}

int icon_rasterise(const icon_gray *img, unsigned n, unsigned char *ink)
{
    if (img == NULL || ink == NULL || img->pixels == NULL || img->width < n ||
        img->height < n) {
        return -1;
    }
    for (unsigned y = 0; y < n; ++y) {
        for (unsigned x = 0; x < n; ++x) {
            const unsigned x0 = x * img->width / n;
            const unsigned x1 = (x + 1) * img->width / n;
            const unsigned y0 = y * img->height / n;
            const unsigned y1 = (y + 1) * img->height / n;
            unsigned long long acc = 0;
            unsigned cnt = 0;
            for (unsigned sy = y0; sy < y1; ++sy) {
                for (unsigned sx = x0; sx < x1; ++sx) {
                    acc += img->pixels[sy * img->width + sx];
                    ++cnt;
                }
            }
            ink[y * n + x] = (unsigned char)((cnt > 0) ? (acc / cnt) : 255u);
        }
    }

    unsigned long long border = 0;
    unsigned bn = 0;
    for (unsigned i = 0; i < n; ++i) {
        border += ink[i];
        border += ink[(n - 1) * n + i];
        bn += 2;
    }
    for (unsigned i = 1; i + 1 < n; ++i) {
        border += ink[i * n];
        border += ink[i * n + n - 1];
        bn += 2;
    }
    const int dark_page = (border / (bn ? bn : 1)) < 128;

    unsigned lo = 255, hi = 0;
    for (unsigned i = 0; i < n * n; ++i) {
        const unsigned v = dark_page ? (255u - ink[i]) : ink[i];
        if (v < lo) {
            lo = v;
        }
        if (v > hi) {
            hi = v;
        }
    }
    const unsigned cut = lo + (hi - lo) * 2u / 5u; /* ink is the darker two fifths */
    for (unsigned i = 0; i < n * n; ++i) {
        const unsigned v = dark_page ? (255u - ink[i]) : ink[i];
        ink[i] = (v <= cut) ? 1u : 0u;
    }
    return 0;
}
