/* png_sig.c — is this a file we can decode, and what shape is it?
 *
 * The signature and the IHDR are the only two places where the container decides
 * whether the image is supported at all. Keeping them together means the refusal
 * policy (8-bit, non-interlaced, gray or RGB, sane dimensions) sits in one file
 * that a reader can check against the PNG spec instead of being scattered through
 * the chunk loop.
 */

#include "png_internal.h"

#include <string.h>

#include "apps/gallery/png_decode.h"

static const uint8_t PNG_SIG[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};

/* IHDR is 13 bytes: width, height, depth, colour type, compression, filter,
 * interlace. Compression and filter must be 0 per the spec, and a file claiming
 * otherwise is unsupported rather than broken. */
#define IHDR_LEN 13
#define PNG_MAX_DIM 8192

uint32_t png_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) |
           (uint32_t)p[3];
}

int png_check_signature(const uint8_t *data, size_t len)
{
    if (data == NULL || len < sizeof(PNG_SIG)) {
        return PNG_ERR_TRUNCATED;
    }
    return (memcmp(data, PNG_SIG, sizeof(PNG_SIG)) == 0) ? PNG_OK
                                                         : PNG_ERR_SIGNATURE;
}

int png_parse_ihdr(const uint8_t *body, size_t clen, png_header *hdr)
{
    if (body == NULL || hdr == NULL) {
        return PNG_ERR_TRUNCATED;
    }
    if (clen < IHDR_LEN) {
        return PNG_ERR_TRUNCATED;
    }
    const unsigned width = png_be32(body);
    const unsigned height = png_be32(body + 4);
    const int depth = body[8];
    const int ctype = body[9];
    const int compression = body[10];
    const int filter = body[11];
    const int interlace = body[12];

    /* Refuse what we cannot decode correctly: a half-decoded image on e-ink
     * looks like a driver fault, not like a file we declined. */
    if (depth != 8 || interlace != 0 || compression != 0 || filter != 0) {
        return PNG_ERR_UNSUPPORTED;
    }
    if (ctype != 0 && ctype != 2) { /* palette and alpha are not supported */
        return PNG_ERR_UNSUPPORTED;
    }
    if (width == 0 || height == 0 || width > PNG_MAX_DIM || height > PNG_MAX_DIM) {
        return PNG_ERR_UNSUPPORTED;
    }
    hdr->width = width;
    hdr->height = height;
    hdr->color_type = ctype;
    return PNG_OK;
}
