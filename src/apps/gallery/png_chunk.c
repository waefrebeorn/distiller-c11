/* png_chunk.c — the walk: signature, then chunks in file order.
 *
 * This file is only the loop. What a chunk *means* is in png_sig.c (IHDR and the
 * supported-variant policy) and png_idat.c (CRC and assembly), so the loop can be
 * read as the format's grammar: 8-byte signature, then [length][type][data][crc]
 * until IEND.
 *
 * Scope is deliberate: 8-bit, non-interlaced, colour type 0 (gray) or 2 (RGB).
 * Everything else is refused by code instead of decoded wrongly, because a
 * half-decoded image on e-ink looks like a driver bug.
 */

#include "png_internal.h"

#include <string.h>

#include "apps/gallery/png_decode.h"

int png_collect(const uint8_t *data, size_t len, png_header *hdr, png_idat *idat)
{
    if (idat != NULL) {
        idat->data = NULL;
        idat->len = 0;
        idat->cap = 0;
    }
    if (hdr != NULL) {
        hdr->width = 0;
        hdr->height = 0;
        hdr->color_type = 0;
    }
    if (data == NULL || len < 8 || hdr == NULL || idat == NULL) {
        return PNG_ERR_TRUNCATED;
    }
    const int sig = png_check_signature(data, len);
    if (sig != PNG_OK) {
        return sig;
    }

    int seen_ihdr = 0;
    size_t pos = 8;
    int rc = PNG_OK;

    while (pos + 8 <= len) {
        const uint32_t clen = png_be32(data + pos);
        const uint8_t *type4 = data + pos + 4;
        if (pos + 12 + (size_t)clen > len) {
            rc = PNG_ERR_TRUNCATED;
            break;
        }
        const uint8_t *body = data + pos + 8;
        const uint32_t stored_crc = png_be32(body + clen);

        if (memcmp(type4, "IHDR", 4) == 0) {
            rc = png_parse_ihdr(body, clen, hdr);
            if (rc != PNG_OK) {
                break;
            }
            seen_ihdr = 1;
        } else if (memcmp(type4, "IDAT", 4) == 0) {
            if (!seen_ihdr) {
                rc = PNG_ERR_TRUNCATED; /* IDAT before the header it describes */
                break;
            }
            if (!png_crc_ok(type4, body, clen, stored_crc)) {
                rc = PNG_ERR_CRC;
                break;
            }
            if (png_idat_append(idat, body, clen) != 0) {
                rc = PNG_ERR_NOMEM;
                break;
            }
        } else if (memcmp(type4, "IEND", 4) == 0) {
            break;
        }
        pos += 12 + (size_t)clen;
    }

    if (rc == PNG_OK && (!seen_ihdr || idat->len == 0)) {
        rc = PNG_ERR_TRUNCATED;
    }
    if (rc != PNG_OK) {
        png_idat_free(idat);
    }
    return rc;
}
