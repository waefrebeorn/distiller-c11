/* png_chunk.c — PNG container handling: signature, IHDR, IDAT, CRC.
 *
 * Decides whether this is a file we can decode at all. Nothing here inflates or
 * touches pixels, so every failure it can report is a property of the file's
 * bytes rather than of the image data.
 *
 * Scope is deliberate: 8-bit, non-interlaced, colour type 0 (gray) or 2 (RGB).
 * Everything else is refused by code instead of decoded wrongly, because a
 * half-decoded image on e-ink looks like a driver bug.
 *
 * CRC is verified on IDAT: a truncated download is the common failure when
 * images arrive over the network, and a silent "decoded" is worse than an error.
 */

#include "png_internal.h"

#include <stdlib.h>
#include <string.h>

#include "apps/gallery/png_decode.h"
#include "codec/wubu_crc32.h"

static const uint8_t PNG_SIG[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) |
           (uint32_t)p[3];
}

/* Growable IDAT sink: an image may arrive as one or more IDAT chunks. */
typedef struct {
    png_idat out;
    size_t cap;
} sink;

static int sink_add(sink *s, const uint8_t *chunk, size_t n)
{
    if (s->out.len + n > s->cap) {
        size_t ncap = s->cap ? s->cap : 4096;
        while (ncap < s->out.len + n) {
            ncap *= 2;
        }
        uint8_t *nd = realloc(s->out.data, ncap);
        if (nd == NULL) {
            return -1;
        }
        s->out.data = nd;
        s->cap = ncap;
    }
    memcpy(s->out.data + s->out.len, chunk, n);
    s->out.len += n;
    return 0;
}

void png_idat_free(png_idat *idat)
{
    if (idat != NULL) {
        free(idat->data);
        idat->data = NULL;
        idat->len = 0;
    }
}

int png_collect(const uint8_t *data, size_t len, png_header *hdr, png_idat *idat)
{
    if (idat != NULL) {
        idat->data = NULL;
        idat->len = 0;
    }
    if (hdr != NULL) {
        hdr->width = 0;
        hdr->height = 0;
        hdr->color_type = 0;
    }
    if (data == NULL || len < 8 || hdr == NULL || idat == NULL) {
        return PNG_ERR_TRUNCATED;
    }
    if (memcmp(data, PNG_SIG, 8) != 0) {
        return PNG_ERR_SIGNATURE;
    }

    unsigned width = 0, height = 0;
    int depth = 0, ctype = -1, interlace = 0;
    int seen_ihdr = 0;
    sink s = {{NULL, 0}, 0};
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
            if (sink_add(&s, body, clen) != 0) {
                rc = PNG_ERR_NOMEM;
                break;
            }
        } else if (memcmp(ctype4, "IEND", 4) == 0) {
            break;
        }
        pos += 12 + (size_t)clen;
    }

    if (rc == PNG_OK && (!seen_ihdr || s.out.len == 0)) {
        rc = PNG_ERR_TRUNCATED;
    }
    if (rc != PNG_OK) {
        png_idat_free(&s.out);
        return rc;
    }
    hdr->width = width;
    hdr->height = height;
    hdr->color_type = ctype;
    *idat = s.out;
    return PNG_OK;
}
