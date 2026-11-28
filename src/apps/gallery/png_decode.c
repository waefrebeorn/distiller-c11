/* png_decode.c — PNG chunks, zlib, filters -> 8-bit grayscale.
 *
 * Scope is deliberate: 8-bit, non-interlaced, colour type 0 (gray) or 2 (RGB).
 * Everything else is refused by code (PNG_ERR_UNSUPPORTED) instead of decoded
 * wrongly, because a half-decoded image on e-ink looks like a driver bug.
 *
 * CRC is verified on IHDR/IDAT: a truncated download is the common failure when
 * images arrive over the network, and a silent "decoded" is worse than an error.
 */

#include "png_decode.h"
#include "png_filter.h"

#include "image/image.h"

#include <stdlib.h>
#include <string.h>
#include "codec/wubu_zlib.h"
#include "codec/wubu_crc32.h"

static const uint8_t PNG_SIG[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) |
           (uint32_t)p[3];
}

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

/* Growable IDAT sink: images arrive as one or more IDAT chunks. */
typedef struct {
    uint8_t *data;
    size_t len;
    size_t cap;
} sink;

static int sink_add(sink *s, const uint8_t *chunk, size_t n)
{
    if (s->len + n > s->cap) {
        size_t ncap = s->cap ? s->cap : 4096;
        while (ncap < s->len + n) {
            ncap *= 2;
        }
        uint8_t *nd = realloc(s->data, ncap);
        if (nd == NULL) {
            return -1;
        }
        s->data = nd;
        s->cap = ncap;
    }
    memcpy(s->data + s->len, chunk, n);
    s->len += n;
    return 0;
}

int png_decode_gray(const uint8_t *data, size_t len, png_image *out)
{
    if (out != NULL) {
        out->width = 0;
        out->height = 0;
        out->gray = NULL;
    }
    if (data == NULL || len < 8 || out == NULL) {
        return PNG_ERR_TRUNCATED;
    }
    if (memcmp(data, PNG_SIG, 8) != 0) {
        return PNG_ERR_SIGNATURE;
    }

    unsigned width = 0, height = 0;
    int depth = 0, ctype = -1, interlace = 0;
    int seen_ihdr = 0;
    sink idat = {NULL, 0, 0};
    size_t pos = 8;
    int rc = PNG_OK;

    while (pos + 8 <= len) {
        const uint32_t clen = be32(data + pos);
        const uint8_t *ctype4 = data + pos + 4;
        if (pos + 12 + (size_t)clen > len) {
            rc = PNG_ERR_TRUNCATED;
            break;
        }
        const uint8_t *body = data + pos + 8;
        const uint32_t stored_crc = be32(body + clen);

        if (memcmp(ctype4, "IHDR", 4) == 0) {
            if (clen < 13) {
                rc = PNG_ERR_TRUNCATED;
                break;
            }
            width = be32(body);
            height = be32(body + 4);
            depth = body[8];
            ctype = body[9];
            interlace = body[12];
            seen_ihdr = 1;
            if (depth != 8 || interlace != 0 || (ctype != 0 && ctype != 2)) {
                rc = PNG_ERR_UNSUPPORTED;
                break;
            }
            if (width == 0 || height == 0 || width > 8192 || height > 8192) {
                rc = PNG_ERR_UNSUPPORTED;
                break;
            }
        } else if (memcmp(ctype4, "IDAT", 4) == 0) {
            if (!seen_ihdr) {
                rc = PNG_ERR_TRUNCATED;
                break;
            }
            /* CRC-32 covers the 4-byte type then the data. */
            uint32_t crc = WUBU_CRC32_INIT_STATE;
            crc = wubu_crc32_run(crc, ctype4, 4);
            crc = wubu_crc32_run(crc, body, clen);
            crc ^= 0xFFFFFFFFu;
            if (crc != stored_crc) {
                rc = PNG_ERR_CRC;
                break;
            }
            if (sink_add(&idat, body, clen) != 0) {
                rc = PNG_ERR_NOMEM;
                break;
            }
        } else if (memcmp(ctype4, "IEND", 4) == 0) {
            break;
        }
        pos += 12 + (size_t)clen;
    }

    if (rc == PNG_OK && (!seen_ihdr || idat.len == 0)) {
        rc = PNG_ERR_TRUNCATED;
    }
    if (rc != PNG_OK) {
        free(idat.data);
        return rc;
    }

    const size_t bpp = (ctype == 2) ? 3 : 1;
    const size_t stride = (size_t)width * bpp;
    const size_t raw_len = (stride + 1) * (size_t)height;
    uint8_t *raw = malloc(raw_len);
    if (raw == NULL) {
        free(idat.data);
        return PNG_ERR_NOMEM;
    }
    /* WuBuOS's own inflater: no libz on the device, one implementation of
     * DEFLATE in the tree. */
    uint32_t got = 0;
    const int zrc = wubu_inflate(idat.data, (uint32_t)idat.len, raw, (uint32_t)raw_len,
                                 &got, NULL);
    free(idat.data);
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
