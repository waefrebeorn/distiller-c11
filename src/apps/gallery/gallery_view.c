/* gallery_view.c — image file to packed 1-bpp frame.
 *
 * Fit, then dither, then pack. Fit is "contain" (whole image visible, white
 * bands on the short axis) rather than "cover", because cropping a portrait
 * photo to a 240x416 panel silently loses the subject.
 *
 * The grayscale canvas the panel gets is the same one the menu renderer feeds
 * the dither: one dither pipeline in the tree, not a second one for photos.
 */

#include "gallery_view.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/gallery/png_decode.h"
#include "dither/dither.h"
#include "image/image.h"
#include "pack/pack.h"

static int read_file(const char *path, uint8_t **out, size_t *out_len)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return -1;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return -1;
    }
    const long sz = ftell(f);
    if (sz <= 0 || sz > (16L << 20)) {
        fclose(f);
        return -1;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return -1;
    }
    uint8_t *buf = malloc((size_t)sz);
    if (buf == NULL) {
        fclose(f);
        return -1;
    }
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        free(buf);
        fclose(f);
        return -1;
    }
    fclose(f);
    *out = buf;
    *out_len = (size_t)sz;
    return 0;
}

/* Scale by integer ratio then place centred on a white canvas. Nearest
 * neighbour keeps a dithered look honest: bilinear on a 1-bit panel mostly
 * invents mid-grey that the dither then has to undo. */
static void place_contain(const png_image *img, uint8_t *canvas, size_t w, size_t h)
{
    size_t dw = w, dh = h;
    const size_t sw = img->width, sh = img->height;
    if (sw == 0 || sh == 0) {
        return;
    }
    /* contain: the limiting axis sets the scale */
    if ((size_t)sw * h >= (size_t)sh * w) {
        dh = (sh * w) / sw;
        if (dh == 0) {
            dh = 1;
        }
    } else {
        dw = (sw * h) / sh;
        if (dw == 0) {
            dw = 1;
        }
    }
    uint8_t *scaled = malloc(dw * dh);
    if (scaled == NULL) {
        return;
    }
    image_resize_nearest(img->gray, sw, sh, scaled, dw, dh);
    const size_t ox = (w - dw) / 2;
    const size_t oy = (h - dh) / 2;
    for (size_t y = 0; y < dh; y++) {
        memcpy(canvas + (y + oy) * w + ox, scaled + y * dw, dw);
    }
    free(scaled);
}

int gallery_render(const char *path, size_t width, size_t height,
                   uint8_t *packed_out, size_t frame_bytes,
                   char *err, size_t errcap)
{
    if (path == NULL || packed_out == NULL || width == 0 || height == 0) {
        return -1;
    }
    uint8_t *data = NULL;
    size_t len = 0;
    if (read_file(path, &data, &len) != 0) {
        snprintf(err, errcap, "cannot read %s", path);
        return -1;
    }
    png_image img;
    const int rc = png_decode_gray(data, len, &img);
    free(data);
    if (rc != PNG_OK) {
        snprintf(err, errcap, "%s: %s", path, png_error_name(rc));
        return -1;
    }

    uint8_t *canvas = malloc(width * height);
    dither_ctx *d = dither_create(width, height);
    uint8_t *bin = malloc(width * height);
    pack_ctx *pk = pack_create(width, height);
    if (canvas == NULL || d == NULL || bin == NULL || pk == NULL) {
        free(canvas);
        free(bin);
        dither_free(d);
        pack_free(pk);
        png_free(&img);
        snprintf(err, errcap, "out of memory");
        return -1;
    }

    memset(canvas, 255, width * height); /* white letterbox, like paper */
    place_contain(&img, canvas, width, height);
    png_free(&img);

    /* pack_bits() takes no capacity, so the caller's buffer must be checked
     * BEFORE the write, not compared afterwards. */
    const size_t need = pack_size(pk);
    if (frame_bytes < need) {
        free(canvas);
        free(bin);
        dither_free(d);
        pack_free(pk);
        snprintf(err, errcap, "frame buffer too small (%zu, need %zu)",
                 frame_bytes, need);
        return -1;
    }
    dither_bayer8(d, canvas, bin);
    const long written = pack_bits(pk, bin, packed_out);
    free(canvas);
    free(bin);
    dither_free(d);
    pack_free(pk);
    if (written <= 0 || (size_t)written != frame_bytes) {
        snprintf(err, errcap, "pack wrote %ld of %zu bytes", written, frame_bytes);
        return -1;
    }
    return 0;
}
