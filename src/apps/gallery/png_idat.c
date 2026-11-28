/* png_idat.c — IDAT assembly: verify then concatenate.
 *
 * Two jobs that always happen together, and both are about bytes rather than
 * pixels: the CRC check is the only thing standing between a truncated download
 * and a "decoded" image made of noise, and an image may legally arrive as several
 * IDAT chunks that the inflater must see as one stream.
 */

#include "png_internal.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/gallery/png_decode.h"
#include "codec/wubu_crc32.h"

int png_crc_ok(const uint8_t *type4, const uint8_t *body, size_t clen,
               uint32_t stored)
{
    if (type4 == NULL || body == NULL) {
        return 0;
    }
    uint32_t crc = WUBU_CRC32_INIT_STATE;
    crc = wubu_crc32_run(crc, type4, 4);
    crc = wubu_crc32_run(crc, body, clen);
    crc ^= 0xFFFFFFFFu;
    return crc == stored;
}

int png_idat_append(png_idat *dst, const uint8_t *chunk, size_t n)
{
    if (dst == NULL || chunk == NULL || n == 0) {
        return 0; /* nothing to add is not a failure */
    }
    /* Grow by doubling: a PNG may legally carry many small IDAT chunks, and
     * reallocating to the exact size each time is quadratic in the worst case. */
    const size_t need = dst->len + n;
    if (need > dst->cap) {
        size_t ncap = dst->cap ? dst->cap : 4096;
        while (ncap < need) {
            ncap *= 2;
        }
        uint8_t *grown = realloc(dst->data, ncap);
        if (grown == NULL) {
            return PNG_ERR_NOMEM;
        }
        dst->data = grown;
        dst->cap = ncap;
    }
    memcpy(dst->data + dst->len, chunk, n);
    dst->len = need;
    return 0;
}

void png_idat_free(png_idat *idat)
{
    if (idat != NULL) {
        free(idat->data);
        idat->data = NULL;
        idat->len = 0;
        idat->cap = 0;
    }
}
