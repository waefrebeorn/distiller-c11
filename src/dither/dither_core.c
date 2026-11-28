/* dither_core.c — the dither context, and the kernel that needs no scratch.
 *
 * The context exists for one reason: Floyd-Steinberg carries error between rows,
 * so its two float rows are allocated once per frame rather than per row. Bayer
 * and threshold ignore the scratch entirely, which is why they can share this
 * trivial object without paying for anything.
 */

#include "dither_internal.h"

#include <stdlib.h>

dither_ctx *dither_create(size_t width, size_t height)
{
    if (width == 0 || height == 0) {
        return NULL;
    }
    dither_ctx *ctx = calloc(1, sizeof(*ctx));
    if (ctx == NULL) {
        return NULL;
    }
    ctx->width = width;
    ctx->height = height;
    ctx->err_cur = calloc(width, sizeof(float));
    ctx->err_next = calloc(width, sizeof(float));
    if (ctx->err_cur == NULL || ctx->err_next == NULL) {
        free(ctx->err_cur);
        free(ctx->err_next);
        free(ctx);
        return NULL;
    }
    return ctx;
}

void dither_free(dither_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    free(ctx->err_cur);
    free(ctx->err_next);
    free(ctx);
}

/* Straight binarisation: everything over mid-grey becomes white. Kept even
 * though the ordered and diffused kernels are better for photos, because a
 * screenshot or a scanned document has no gradients to preserve and this is the
 * honest rendition of it. */
int dither_threshold(dither_ctx *ctx, const uint8_t *src, uint8_t *dst)
{
    if (ctx == NULL || src == NULL || dst == NULL) {
        return -1;
    }
    const size_t n = ctx->width * ctx->height;
    for (size_t i = 0; i < n; ++i) {
        dst[i] = (src[i] > 128) ? 255 : 0;
    }
    return 0;
}
