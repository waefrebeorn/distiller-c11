/*
 * wubu_inflate.c -- the IN-KERNEL DEFLATE (RFC 1951) drivers.
 *
 * Ported, byte-for-byte in algorithm, from the project's wubuzip inflater
 * (slermes/lib/libwubuoffice/src/wubuzip/inflate.c + block.c + huffman.c
 * + fixed.c + bit.c). The original used a heap-growable output buffer and
 * host libc malloc; the kernel version is freestanding: the decoder writes
 * straight into the caller-supplied destination buffer (no allocation inside
 * the hot path except the transient Huffman tables, which use mem_alloc).
 *
 * Algorithm preserved exactly:
 *   - LSB-first bit reader (feeds zero bits at EOF, corrupt-stream guard).
 *   - Canonical Huffman construction (Adler/puff.c style).
 *   - Fixed and dynamic block handling, length/distance base+extra tables.
 *   - end-of-block symbol 256 terminates the stream.
 *
 * This file is the block loop and the two entry points. The rest of what used to
 * be one 348-line translation unit now lives where it belongs:
 *
 *   wubu_zlib_internal.h  the bit reader and the output sink (inline: innermost loop)
 *   wubu_huff.c           build a canonical code, decode one symbol, fixed lengths
 *   wubu_block.c          the RFC 1951 tables; one block, fixed or dynamic
 *   wubu_gunzip.c         gzip header parsing and adler32
 */
#include "wubu_zlib_internal.h"
#include "wubu_zlib.h"

/* ── the raw DEFLATE driver ──────────────────────────────────────── */
static int inflate_raw(const uint8_t *src, uint32_t slen,
                       uint8_t *dst, uint32_t dcap,
                       uint32_t *out_len, uint32_t *src_consumed) {
    wubu_br b; br_init(&b, src, slen);
    wubu_sink out = { .dst = dst, .cap = dcap, .len = 0 };
    uint32_t guard = 0;
    wubu_huff lit, dist;

    for (;;) {
        if (++guard > 1000000) return -1;   /* corrupt-stream guard */
        int bfinal = (int)br_get(&b, 1);
        int btype  = (int)br_get(&b, 2);
        int rc;
        if (btype == 0) {
            /* stored / uncompressed block */
            br_align(&b);
            if (b.pos + 4 > b.len) return -1;
            uint32_t len  = (uint32_t)src[b.pos]
                          | ((uint32_t)src[b.pos + 1] << 8);
            b.pos += 4;                      /* skip LEN + NLEN */
            for (uint32_t i = 0; i < len; i++) {
                if (b.pos >= b.len) return -1;
                if (sink_put(&out, src[b.pos++])) return -2;
            }
        } else if (btype == 1) {
            uint8_t ll[288], dd[32];
            fixed_litlen(ll);
            fixed_dist(dd);
            if (huff_build(&lit, ll, 288) != 0 ||
                huff_build(&dist, dd, 32) != 0) return -1;
            rc = block_decode(&b, &lit, &dist, &out);
            if (rc) return rc;
        } else if (btype == 2) {
            rc = block_dynamic(&b, &lit, &dist, &out);
            if (rc) return rc;
        } else {
            return -1;                      /* btype == 3: reserved/error */
        }
        if (bfinal) break;
    }
    *out_len = out.len;
    *src_consumed = b.pos;
    return 0;
}

int wubu_inflate_raw(const uint8_t *src, uint32_t slen,
                     uint8_t *dst, uint32_t dcap,
                     uint32_t *out_len, uint32_t *src_consumed) {
    return inflate_raw(src, slen, dst, dcap, out_len, src_consumed);
}

/*
 * Full zlib stream: 2-byte header (CMF+FLG) | raw DEFLATE | adler32.
 * The CM field must be 8 (deflate) and the CINFO field must be <= 7 (32K window).
 *
 * The trailer is verified when it is present. It used to be skipped, which meant a
 * corrupt member decoded into plausible garbage and returned success -- a checksum
 * nobody checks is worse than no checksum, because callers were told integrity was
 * covered. A stream that simply ends without a trailer is still accepted (the
 * caller may be feeding a body it already framed), so -3 means "trailer present and
 * wrong", which is a different thing from -1 "malformed".
 */
int wubu_inflate(const uint8_t *src, uint32_t slen,
                 uint8_t *dst, uint32_t dcap,
                 uint32_t *out_len, uint32_t *src_consumed) {
    if (slen < 2) return -1;
    uint8_t cm = src[0] & 0x0f;
    uint8_t cinfo = (src[0] >> 4) & 0x0f;
    if (cm != 8) return -1;            /* not deflate */
    if (cinfo > 7) return -1;          /* window too large */
    /* FLG must be such that (CMF*256 + FLG) % 31 == 0 */
    if (((src[0] * 256 + src[1]) % 31) != 0) return -1;

    uint32_t consumed = 0;
    int rc = inflate_raw(src + 2, slen - 2, dst, dcap, out_len, &consumed);
    if (rc != 0) return rc;
    uint32_t total = 2 + consumed;
    if (total + 4 <= slen) {
        const uint8_t *t = src + total;
        const uint32_t want = ((uint32_t)t[0] << 24) | ((uint32_t)t[1] << 16) |
                              ((uint32_t)t[2] << 8) | (uint32_t)t[3];
        const uint32_t got = wubu_adler32(dst, *out_len);
        total += 4;
        if (want != got) {
            if (src_consumed) *src_consumed = total;
            return -3;                 /* checksum present and wrong */
        }
    }
    if (src_consumed) *src_consumed = total;
    return 0;
}
