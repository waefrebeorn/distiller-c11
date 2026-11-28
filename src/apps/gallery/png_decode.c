/* png_decode.c — IDAT bytes and scanline filters to 8-bit grayscale.
 *
 * The container half (signature, IHDR, chunk walk, CRC) is png_chunk.c; this
 * file takes the already-validated IDAT payload and the header it came with.
 * Splitting there is what lets the file-level tests run without an inflater and
 * the pixel-level tests run without a container.
 */

#include "png_decode.h"
#include "png_filter.h"
#include "png_internal.h"

#include "image/image.h"

#include <stdlib.h>
#include <string.h>
#include "codec/wubu_zlib.h"

const char *png_error_name(int code)
{
    switch (code) {
    case PNG_OK: return "ok";
    case PNG_ERR_SIGNATURE: return "not a png";
    case PNG_ERR_TRUNCATED: return "truncated";
    case PNG_ERR_UNSUPPORTED: return "unsupported png variant";
    case PNG_ERR_INFLATE: return "inflate failed";
    case PNG_ERR_FILTER: return "bad scanline filter";
    case PNG_ERR_NOMEM: return "out of memory";
    case PNG_ERR_CRC: return "crc mismatch";
    default: return "unknown";
    }
}

void png_free(png_image *img)
{
    if (img != NULL) {
        free(img->gray);
        img->gray = NULL;
        img->width = 0;
        img->height = 0;
    }
}

int png_decode_gray(const uint8_t *data, size_t len, png_image *out)
{
    if (out != NULL) {
        out->width = 0;
        out->height = 0;
        out->gray = NULL;
    }
    if (out == NULL) {
        return PNG_ERR_TRUNCATED;
    }

    png_header hdr;
    png_idat idat;
    const int crc = png_collect(data, len, &hdr, &idat);
    if (crc != PNG_OK) {
        return crc;
    }
    const unsigned width = hdr.width, height = hdr.height;
    const int ctype = hdr.color_type;

    const size_t bpp = (ctype == 2) ? 3 : 1;
    const size_t stride = (size_t)width * bpp;
    const size_t raw_len = (stride + 1) * (size_t)height;
    uint8_t *raw = malloc(raw_len);
    if (raw == NULL) {
        png_idat_free(&idat);
        return PNG_ERR_NOMEM;
    }
    /* WuBuOS's own inflater: no libz on the device, one implementation of
     * DEFLATE in the tree. */
    uint32_t got = 0;
    const int zrc = wubu_inflate(idat.data, (uint32_t)idat.len, raw, (uint32_t)raw_len,
                                 &got, NULL);
    png_idat_free(&idat);
    if (zrc != 0 || (size_t)got < raw_len) {
        free(raw);
        return PNG_ERR_INFLATE;
    }

    uint8_t *rgb = (ctype == 2) ? malloc((size_t)width * height * 3) : NULL;
    uint8_t *gray = malloc((size_t)width * height);
    if (gray == NULL || (ctype == 2 && rgb == NULL)) {
        free(raw);
        free(rgb);
        free(gray);
        return PNG_ERR_NOMEM;
    }

    const uint8_t *prev = NULL;
    for (unsigned y = 0; y < height; y++) {
        uint8_t *line = raw + (size_t)y * (stride + 1);
        const uint8_t filter = line[0];
        uint8_t *row = line + 1;
        if (png_unfilter_row(filter, row, prev, stride, bpp) != 0) {
            free(raw);
            free(rgb);
            free(gray);
            return PNG_ERR_FILTER;
        }
        if (ctype == 0) {
            memcpy(gray + (size_t)y * width, row, width);
        } else {
            memcpy(rgb + (size_t)y * stride, row, stride);
        }
        prev = row;
    }
    free(raw);

    if (ctype == 2) {
        /* One conversion pass through the shared image module: RGB->luma has a
         * single definition in the tree, and it is the same one the rest of the
         * render path uses. */
        image_rgb_to_gray(rgb, width, height, 0, gray);
        free(rgb);
    }

    out->width = width;
    out->height = height;
    out->gray = gray;
    return PNG_OK;
}
