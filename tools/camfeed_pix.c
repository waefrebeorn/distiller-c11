/* camfeed_pix.c — pixel conversion and the rig measurements.
 *
 * The camera's native type is NV12 (asking Media Foundation for RGB32 at
 * 2592x1944 returns MF_E_INVALIDMEDIATYPE), so the feed converts in-process
 * rather than depending on a registered MF video processor.
 *
 * Measurement is exact, not sampled: a 256-bin luma histogram per region gives
 * the p95 in one pass. The panel/card ratio compares those two percentiles in
 * linear light, which is the number that answers "is the screen dirty or is
 * the room blue".
 */

#include "camfeed_rig.h"

#include <math.h>
#include <string.h>

static inline BYTE clamp_u8(int v)
{
    return (BYTE)(v < 0 ? 0 : (v > 255 ? 255 : v));
}

/* BT.601 limited-range NV12 -> top-down BGRX32 */
void nv12_to_rgb32(const BYTE *src, DWORD len, int w, int h, int stride, BYTE *dst)
{
    if (stride <= 0) {
        stride = (int)(((unsigned long long)len * 2ull) / (3ull * (unsigned)h));
        if (stride < w) {
            stride = w;
        }
    }
    const BYTE *yp = src;
    const BYTE *uv = src + (size_t)stride * (size_t)h;
    for (int y = 0; y < h; y++) {
        const BYTE *yr = yp + (size_t)y * (size_t)stride;
        const BYTE *ur = uv + (size_t)(y / 2) * (size_t)stride;
        BYTE *o = dst + (size_t)y * (size_t)w * 4;
        for (int x = 0; x < w; x++) {
            int c = (int)yr[x] - 16;
            int d = (int)ur[(x / 2) * 2] - 128;
            int e = (int)ur[(x / 2) * 2 + 1] - 128;
            if (c < 0) {
                c = 0;
            }
            int r = (298 * c + 409 * e + 128) >> 8;
            int g = (298 * c - 100 * d - 208 * e + 128) >> 8;
            int b = (298 * c + 516 * d + 128) >> 8;
            o[x * 4 + 0] = clamp_u8(b);
            o[x * 4 + 1] = clamp_u8(g);
            o[x * 4 + 2] = clamp_u8(r);
            o[x * 4 + 3] = 255;
        }
    }
}

/* RGB32 -> top-down BGRX32, honouring a negative (bottom-up) stride */
void rgb32_to_rgb32(const BYTE *src, int w, int h, int stride, BYTE *dst)
{
    if (stride == 0) {
        stride = w * 4;
    }
    for (int y = 0; y < h; y++) {
        int sy = (stride < 0) ? (h - 1 - y) : y;
        const BYTE *s = src + (size_t)sy * (size_t)(stride < 0 ? -stride : stride);
        memcpy(dst + (size_t)y * (size_t)w * 4, s, (size_t)w * 4);
    }
}

static double pct_from_hist(const unsigned *hist, unsigned total, double p)
{
    if (total == 0) {
        return 0.0;
    }
    unsigned target = (unsigned)(p * (double)total);
    unsigned acc = 0;
    for (int v = 0; v < 256; v++) {
        acc += hist[v];
        if (acc >= target) {
            return (double)v;
        }
    }
    return 255.0;
}

double luma_p95(const BYTE *px, int stride_bytes, int x, int y, int w, int h)
{
    unsigned hist[256];
    memset(hist, 0, sizeof(hist));
    unsigned total = 0;
    for (int r = y; r < y + h; r++) {
        const BYTE *p = px + (size_t)r * (size_t)stride_bytes + (size_t)x * 4;
        for (int c = 0; c < w; c++, p += 4) {
            /* BGRX32 little-endian: B,G,R,A */
            unsigned l = (unsigned)((p[2] * 77 + p[1] * 150 + p[0] * 29) >> 8);
            if (l > 255) {
                l = 255;
            }
            hist[l]++;
            total++;
        }
    }
    return pct_from_hist(hist, total, 0.95);
}

double lin_light(double v)
{
    return pow(v / 255.0, 2.2);
}

void rig_measure(const BYTE *px, int stride_bytes, int w, int h,
                 double *panel_p95, double *card_p95, double *ratio_pct)
{
    if (panel_p95 != NULL) {
        *panel_p95 = 0.0;
    }
    if (card_p95 != NULL) {
        *card_p95 = 0.0;
    }
    if (ratio_pct != NULL) {
        *ratio_pct = 0.0;
    }
    if (px == NULL || w <= 0 || h <= 0) {
        return;
    }
    const float sx = (float)w / SENSOR_W;
    const float sy = (float)h / SENSOR_H;
    const rig_rect panel = RIG_PANEL;
    const rig_rect card = RIG_CARD;

    const double p =
        luma_p95(px, stride_bytes, (int)(panel.x * sx), (int)(panel.y * sy),
                 (int)(panel.w * sx), (int)(panel.h * sy));
    const double c =
        luma_p95(px, stride_bytes, (int)(card.x * sx), (int)(card.y * sy),
                 (int)(card.w * sx), (int)(card.h * sy));

    if (panel_p95 != NULL) {
        *panel_p95 = p;
    }
    if (card_p95 != NULL) {
        *card_p95 = c;
    }
    if (ratio_pct != NULL && c > 1.0) {
        *ratio_pct = 100.0 * lin_light(p) / lin_light(c);
    }
}
