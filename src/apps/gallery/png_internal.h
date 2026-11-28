#ifndef PNG_INTERNAL_H
#define PNG_INTERNAL_H

/* png_internal.h — the seam between PNG chunk collection and PNG decoding.
 *
 * Not a public header: only the png_* TUs include it. The public surface stays
 * png_decode.h (decode one buffer, get grayscale).
 *
 * Splitting here follows the two failure modes: a malformed *file* (bad signature,
 * truncated chunk, wrong CRC, unsupported variant) is a chunk-layer problem and
 * can be tested without any inflater; a bad *stream* (inflate, scan filter) is the
 * decode layer.
 *
 * File map:
 *   png_sig.c     signature, IHDR parsing and the variant policy
 *   png_idat.c    IDAT assembly: CRC over type+data, growable concatenation
 *   png_chunk.c   the walk that drives both, in file order
 */

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *data; /* concatenated IDAT payloads */
    size_t len;
    size_t cap;    /* allocated, so many IDAT chunks do not realloc per chunk */
} png_idat;

typedef struct {
    unsigned width;
    unsigned height;
    int color_type; /* 0 = gray, 2 = RGB; already validated */
} png_header;

/* Big-endian 32-bit read (chunk lengths and CRCs are network order). */
uint32_t png_be32(const uint8_t *p);

/* 0 (PNG_OK) when the 8-byte signature matches. */
int png_check_signature(const uint8_t *data, size_t len);

/* Validate an IHDR body against what this decoder supports: 8-bit,
 * non-interlaced, colour type 0 or 2, 1..8192 px per side. Returns PNG_OK or
 * PNG_ERR_*. Writes *hdr only on success. */
int png_parse_ihdr(const uint8_t *body, size_t clen, png_header *hdr);

/* CRC-32 over the 4-byte chunk type followed by the data — the type is part of
 * what a PNG CRC covers, which is the bug every hand-rolled checker hits once. */
int png_crc_ok(const uint8_t *type4, const uint8_t *body, size_t clen,
               uint32_t stored);

/* Append one IDAT payload. Returns 0, or PNG_ERR_NOMEM. */
int png_idat_append(png_idat *dst, const uint8_t *chunk, size_t n);

void png_idat_free(png_idat *idat);

/* Walk the chunk list: verify the signature, validate IHDR, CRC-check and
 * concatenate IDAT. Returns PNG_OK or one of the PNG_ERR_* codes (png_decode.h).
 * On success the caller owns `idat->data` and must png_idat_free() it. */
int png_collect(const uint8_t *data, size_t len, png_header *hdr, png_idat *idat);

#endif /* PNG_INTERNAL_H */
