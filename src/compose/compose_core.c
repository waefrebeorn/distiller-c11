/* compose_core.c — canvas lifecycle, buffer access, pen, whole-canvas invert. */

#include "compose_internal.h"

#include <stdlib.h>
#include <string.h>

canvas *canvas_create(size_t width, size_t height)
{
    if (width == 0 || height == 0) {
        return NULL;
    }
    canvas *c = malloc(sizeof(*c));
    if (c == NULL) {
        return NULL;
    }
    c->width = width;
    c->height = height;
    c->pen = 0;
    c->data = malloc(width * height);
    if (c->data == NULL) {
        free(c);
        return NULL;
    }
    memset(c->data, 255, width * height); /* white */
    return c;
}

void canvas_free(canvas *ctx)
{
    if (ctx == NULL) {
        return;
    }
    free(ctx->data);
    free(ctx);
}

uint8_t *canvas_data(canvas *ctx) { return ctx ? ctx->data : NULL; }

size_t canvas_width(const canvas *ctx) { return ctx ? ctx->width : 0; }

size_t canvas_height(const canvas *ctx) { return ctx ? ctx->height : 0; }

void canvas_clear(canvas *ctx, uint8_t value)
{
    if (ctx == NULL) {
        return;
    }
    memset(ctx->data, value, ctx->width * ctx->height);
}

void canvas_set_pen(canvas *ctx, uint8_t value)
{
    if (ctx != NULL) {
        ctx->pen = value;
    }
}

uint8_t canvas_pen(const canvas *ctx) { return ctx ? ctx->pen : 0; }

void canvas_invert(canvas *ctx)
{
    if (ctx == NULL) {
        return;
    }
    const size_t n = ctx->width * ctx->height;
    for (size_t i = 0; i < n; ++i) {
        ctx->data[i] = (uint8_t)(255 - ctx->data[i]);
    }
}
