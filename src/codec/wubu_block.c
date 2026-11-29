/* wubu_block.c — the RFC 1951 tables and one block of a DEFLATE stream.
 *
 * Two entry points: block_decode() runs a block whose codes are already built, and
 * block_dynamic() reads the code lengths that describe the next block before handing
 * over. The length/distance tables live here because nothing else reads them.
 */

#include "wubu_zlib_internal.h"

#include <string.h>

/* ── length/distance tables (RFC 1951 3.2.5) ─────────────────────── */
static const uint16_t k_len_base[29] = {
    3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258
};
static const uint8_t  k_len_extra[29] = {
    0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0
};
static const uint16_t k_dist_base[30] = {
    1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,
    1025,1537,2049,3073,4097,6145,8193,12289,16385,24577
};
static const uint8_t  k_dist_extra[30] = {
    0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13
};

int block_decode(wubu_br *b, const wubu_huff *lit, const wubu_huff *dist,
                 wubu_sink *out) {
    for (;;) {
        int sym = huff_decode(b, lit);
        if (sym < 0) return -1;
        if (sym == 256) return 0;         /* end of block */
        if (sym < 256) {
            if (sink_put(out, (uint8_t)sym)) return -2;
            continue;
        }
        sym -= 257;
        if (sym >= 29) return -1;
        int length = k_len_base[sym] + (int)br_get(b, k_len_extra[sym]);
        int ds = huff_decode(b, dist);
        if (ds < 0 || ds >= 30) return -1;
        int distance = k_dist_base[ds] + (int)br_get(b, k_dist_extra[ds]);
        if ((uint32_t)distance > out->len) return -1;  /* back-window underflow */
        /* Byte at a time on purpose: the copy may overlap itself (run-length), so
         * a memcpy of `length` bytes would read bytes it has not written yet. */
        for (int i = 0; i < length; i++) {
            if (sink_put(out, out->dst[out->len - (uint32_t)distance])) return -2;
        }
    }
}

int block_dynamic(wubu_br *b, wubu_huff *lit, wubu_huff *dist, wubu_sink *out) {
    int hlit  = (int)br_get(b, 5) + 257;
    int hdist = (int)br_get(b, 5) + 1;
    int hclen = (int)br_get(b, 4) + 4;
    /* the order the code-length code lengths arrive in (RFC 1951 3.2.7) */
    static const uint8_t ORD[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    uint8_t cl_len[19];
    memset(cl_len, 0, sizeof cl_len);
    for (int i = 0; i < hclen; i++) cl_len[ORD[i]] = (uint8_t)br_get(b, 3);
    wubu_huff clh;
    if (huff_build(&clh, cl_len, 19) != 0) return -1;

    uint8_t lengths[320];   /* 288 + 32 */
    int n = hlit + hdist;
    int i = 0;
    while (i < n) {
        int s = huff_decode(b, &clh);
        if (s < 0) return -1;
        if (s < 16) {
            lengths[i++] = (uint8_t)s;
        } else if (s == 16) {
            if (i == 0) return -1;        /* nothing to repeat yet */
            int rep = (int)br_get(b, 2) + 3;
            uint8_t v = lengths[i - 1];
            while (rep-- > 0 && i < n) lengths[i++] = v;
        } else if (s == 17) {
            int rep = (int)br_get(b, 3) + 3;
            while (rep-- > 0 && i < n) lengths[i++] = 0;
        } else if (s == 18) {
            int rep = (int)br_get(b, 7) + 11;
            while (rep-- > 0 && i < n) lengths[i++] = 0;
        } else {
            return -1;
        }
    }
    if (huff_build(lit, lengths, hlit) != 0) return -1;
    if (huff_build(dist, lengths + hlit, hdist) != 0) return -1;
    return block_decode(b, lit, dist, out);
}
