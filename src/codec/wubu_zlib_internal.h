#ifndef WUBU_ZLIB_INTERNAL_H
#define WUBU_ZLIB_INTERNAL_H

/* wubu_zlib_internal.h — private to src/codec/. NOT a public header.
 *
 * The inflater was one 348-line translation unit: bit reader, canonical Huffman,
 * block decoding, the raw driver, the zlib wrapper, adler32 and the gzip header
 * parser, all in one file. It is now four, each with one job:
 *
 *   wubu_huff.c      canonical codes: build from lengths, decode one symbol
 *   wubu_block.c     the RFC 1951 tables, one block (fixed, dynamic, EOB)
 *   wubu_inflate.c   the block loop; the raw and zlib entry points
 *   wubu_gunzip.c    the wrappers' own work: gzip header, adler32
 *
 * The bit reader and the output sink are `static inline` here rather than functions
 * in a TU, because both sit in the innermost loop of every block and a call in that
 * position is the one cost this decoder cannot afford. Consumers see wubu_zlib.h.
 */

#include <stdint.h>

/* ── bit reader (LSB-first, RFC 1951 3.1.1) ──────────────────────── */
typedef struct {
    const uint8_t *data;
    uint32_t len;    /* bytes available */
    uint32_t pos;    /* byte cursor */
    uint32_t bitbuf; /* LSB-first accumulator */
    int bitcnt;      /* bits currently in bitbuf */
} wubu_br;

static inline void br_init(wubu_br *b, const uint8_t *d, uint32_t n) {
    b->data = d; b->len = n; b->pos = 0; b->bitbuf = 0; b->bitcnt = 0;
}

/* Read n (1..25) bits LSB-first. EOF feeds zero bits (caller bounds). */
static inline uint32_t br_get(wubu_br *b, int n) {
    while (b->bitcnt < n) {
        if (b->pos >= b->len) {
            b->bitbuf |= 0u;            /* zero-fill at EOF */
            b->bitcnt += 8;
        } else {
            b->bitbuf |= (uint32_t)b->data[b->pos++] << b->bitcnt;
            b->bitcnt += 8;
        }
    }
    uint32_t v = b->bitbuf & ((UINT32_C(1) << n) - 1u);
    b->bitbuf >>= n;
    b->bitcnt -= n;
    return v;
}

static inline void br_align(wubu_br *b) {
    b->bitbuf = 0; b->bitcnt = 0;
}

/* ── canonical Huffman (Adler/puff.c) ────────────────────────────── */
typedef struct {
    uint16_t cnt[16];  /* codes of each length 1..15 */
    uint16_t sym[288]; /* up to 288 literals/lengths */
} wubu_huff;

/* 0 on a complete code, -1 when it is over-subscribed or incomplete. */
int huff_build(wubu_huff *h, const uint8_t *lengths, int n);

/* The next symbol, or -1 if no code of length <= 15 matches. */
int huff_decode(wubu_br *b, const wubu_huff *h);

/* RFC 1951 3.2.6: the fixed codes, as lengths to hand to huff_build(). */
void fixed_litlen(uint8_t out[288]);
void fixed_dist(uint8_t out[32]);

/* ── streaming output sink ───────────────────────────────────────── */
typedef struct {
    uint8_t *dst;
    uint32_t cap;
    uint32_t len;
} wubu_sink;

static inline int sink_put(wubu_sink *s, uint8_t c) {
    if (s->len >= s->cap) return -2;      /* overflow */
    s->dst[s->len++] = c;
    return 0;
}

/* ── one block, or one dynamic block's headers plus its block ────── */
int block_decode(wubu_br *b, const wubu_huff *lit, const wubu_huff *dist,
                 wubu_sink *out);
int block_dynamic(wubu_br *b, wubu_huff *lit, wubu_huff *dist, wubu_sink *out);

#endif /* WUBU_ZLIB_INTERNAL_H */
