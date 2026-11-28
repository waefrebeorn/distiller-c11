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
#include "io/file_read.h"
#include "eink/eink.h"
#include "image/image.h"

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
    /* 16 MiB ceiling: a dithered photo of any sane size fits; a mislabelled
     * archive does not. */
    if (file_read_all(path, 16u << 20, &data, &len, err, errcap) != 0) {
        return -1;
    }
    png_image img;
    const int rc = png_decode_gray(data, len, &img);
    free(data);
    if (rc != PNG_OK) {
        snprintf(err, errcap, "%s: %s", path, png_error_name(rc));
        return -1;
    }

    /* One pipeline for the tree (src/eink): grey buffer in, packed frame out,
     * with the dither and pack scratch owned by the context. The canvas stays
     * here because contain-fit is this app's business, not the pipeline's. */
    uint8_t *canvas = malloc(width * height);
    eink_frame *pipe = eink_create(width, height);
    if (canvas == NULL || pipe == NULL) {
        free(canvas);
        eink_free(pipe);
        png_free(&img);
        snprintf(err, errcap, "out of memory");
        return -1;
    }
    eink_set_dither_mode(pipe, EINK_DITHER_BAYER8);

    memset(canvas, 255, width * height); /* white letterbox, like paper */
    place_contain(&img, canvas, width, height);
    png_free(&img);

    /* eink_render_gray() packs into the caller's buffer with no capacity to
     * check against, so the size is verified BEFORE the write. */
    const size_t need = eink_packed_size(pipe);
    if (frame_bytes < need) {
        free(canvas);
        eink_free(pipe);
        snprintf(err, errcap, "frame buffer too small (%zu, need %zu)",
                 frame_bytes, need);
        return -1;
    }
    const long written = eink_render_gray(pipe, canvas, packed_out);
    free(canvas);
    eink_free(pipe);
    if (written <= 0 || (size_t)written != frame_bytes) {
        snprintf(err, errcap, "pack wrote %ld of %zu bytes", written, frame_bytes);
        return -1;
    }
    return 0;
}
