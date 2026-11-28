/* png_filter.c — the five PNG scanline filters.
 *
 * Each filter predicts a byte from left (a), above (b) and above-left (c); the
 * stored byte is the difference from that prediction, so the decoder adds the
 * prediction back. Getting Paeth's tie-break (< vs <=) wrong shifts whole
 * images by one pixel, which is why this is its own unit with its own test.
 */

#include "png_filter.h"

static uint8_t paeth(uint8_t a, uint8_t b, uint8_t c)
{
    const int p = (int)a + (int)b - (int)c;
    const int pa = (p > a) ? p - a : a - p;
    const int pb = (p > b) ? p - b : b - p;
    const int pc = (p > c) ? p - c : c - p;
    if (pa <= pb && pa <= pc) {
        return a;
    }
    return (pb <= pc) ? b : c;
}

int png_unfilter_row(uint8_t filter, uint8_t *row, const uint8_t *prev,
                     size_t len, size_t bpp)
{
    switch (filter) {
    case 0: /* None */
        break;
    case 1: /* Sub */
        for (size_t i = bpp; i < len; i++) {
            row[i] = (uint8_t)(row[i] + row[i - bpp]);
        }
        break;
    case 2: /* Up */
        if (prev != NULL) {
            for (size_t i = 0; i < len; i++) {
                row[i] = (uint8_t)(row[i] + prev[i]);
            }
        }
        break;
    case 3: /* Average */
        for (size_t i = 0; i < len; i++) {
            const unsigned a = (i >= bpp) ? row[i - bpp] : 0;
            const unsigned b = (prev != NULL) ? prev[i] : 0;
            row[i] = (uint8_t)(row[i] + (uint8_t)((a + b) / 2));
        }
        break;
    case 4: /* Paeth */
        for (size_t i = 0; i < len; i++) {
            const uint8_t a = (i >= bpp) ? row[i - bpp] : 0;
            const uint8_t b = (prev != NULL) ? prev[i] : 0;
            const uint8_t c = (i >= bpp && prev != NULL) ? prev[i - bpp] : 0;
            row[i] = (uint8_t)(row[i] + paeth(a, b, c));
        }
        break;
    default:
        return -1;
    }
    return 0;
}
