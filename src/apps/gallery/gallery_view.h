#ifndef GALLERY_VIEW_H
#define GALLERY_VIEW_H

/* gallery_view.h — one image file to one packed panel frame.
 *
 * The chain is: decode (png_decode) -> fit to the panel with a white letterbox
 * -> dither (Bayer, photos) -> pack MSB-first. Nothing here talks to the panel,
 * so the same function serves on-panel display, the host renderer and tests.
 */

#include <stddef.h>
#include <stdint.h>

/* Render `path` into `packed_out` (frame_bytes long). `err` receives a short
 * human-readable reason on failure. Returns 0 on success. */
int gallery_render(const char *path, size_t width, size_t height,
                   uint8_t *packed_out, size_t frame_bytes,
                   char *err, size_t errcap);

#endif /* GALLERY_VIEW_H */
