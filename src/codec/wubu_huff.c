/* wubu_huff.c — canonical Huffman codes: build from code lengths, decode a symbol.
 *
 * The puff.c construction, unchanged: count the codes of each length, check the code
 * is neither over-subscribed (more codes than the length can hold) nor incomplete
 * (unless it is a single one-bit code), then lay the symbols out in canonical order
 * so decoding is an arithmetic walk rather than a table walk.
 */

#include "wubu_zlib_internal.h"

#include <string.h>

int huff_build(wubu_huff *h, const uint8_t *lengths, int n) {
    int cnt[16], offs[16], left;
    memset(cnt, 0, sizeof cnt);
    for (int i = 0; i < n; i++) cnt[lengths[i]]++;
    cnt[0] = 0;
    left = 1;
    for (int len = 1; len <= 15; len++) {
        left <<= 1;
        left -= cnt[len];
        if (left < 0) return -1;            /* over-subscribed */
    }
    if (left != 0 && (n == 0 || left != 1)) return -1;  /* incomplete */
    offs[1] = 0;
    for (int len = 1; len < 15; len++) offs[len + 1] = offs[len] + cnt[len];
    for (int i = 0; i < n; i++) {
        int len = lengths[i];
        if (len) h->sym[offs[len]++] = (uint16_t)i;
    }
    for (int i = 1; i < 16; i++) h->cnt[i] = (uint16_t)cnt[i];
    h->cnt[0] = 0;
    return 0;
}

/* One bit at a time, narrowing by the count of codes shorter than the current one.
 * This is the slow-but-obvious decoder: it needs no lookup table, so there is no
 * table-size case to get wrong on a 32K window. */
int huff_decode(wubu_br *b, const wubu_huff *h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= 15; len++) {
        code |= (int)br_get(b, 1);
        int count = h->cnt[len];
        if (code - first < count) return h->sym[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

/* RFC 1951 3.2.6: 0-143 -> 8 bits, 144-255 -> 9, 256-279 -> 7, 280-287 -> 8. */
void fixed_litlen(uint8_t out[288]) {
    int i = 0;
    for (; i < 144; i++) out[i] = 8;
    for (; i < 256; i++) out[i] = 9;
    for (; i < 280; i++) out[i] = 7;
    for (; i < 288; i++) out[i] = 8;
}

/* The fixed distance code is a flat 5 bits for all 32 slots. */
void fixed_dist(uint8_t out[32]) {
    for (int i = 0; i < 32; i++) out[i] = 5;
}
