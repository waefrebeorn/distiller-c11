#ifndef PNG_INTERNAL_H
#define PNG_INTERNAL_H

/* png_internal.h — the seam between PNG chunk collection and PNG decoding.
 *
 * Not a public header: only png_chunk.c and png_decode.c include it. The public
 * surface stays png_decode.h (decode one buffer, get grayscale).
 *
 * Splitting here follows the two failure modes: a malformed *file* (bad
 * signature, truncated chunk, wrong CRC, unsupported variant) is a chunk-layer
 * problem and can be tested without any inflater; a bad *stream* (inflate, scan
 * filter) is the decode layer.
 */

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *data; /* concatenated IDAT payloads */
    size_t len;
} png_idat;

typedef struct {
    unsigned width;
    unsigned height;
    int color_type; /* 0 = gray, 2 = RGB; already validated */
} png_header;

/* Walk the chunk list: verify the signature, validate IHDR, CRC-check and
 * concatenate IDAT. Returns PNG_OK or one of the PNG_ERR_* codes (png_decode.h).
 * On success the caller owns `idat->data` and must png_idat_free() it. */
int png_collect(const uint8_t *data, size_t len, png_header *hdr, png_idat *idat);

void png_idat_free(png_idat *idat);

#endif /* PNG_INTERNAL_H */
