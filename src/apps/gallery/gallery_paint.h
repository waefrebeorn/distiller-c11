#ifndef GALLERY_PAINT_H
#define GALLERY_PAINT_H

/* gallery_paint.h — private to src/apps/gallery/.
 *
 * The two things the viewer does to the glass besides browsing, in one place
 * because both are about the waveform rather than about the session:
 *
 *   gallery_first_paint()  the first frame, on the waveform the caller chose
 *   gallery_save_pbm()     write exactly those bytes as P4 for host checking
 *
 * The waveform choice is about cost and baseline, not about the 4G LUT being
 * weak. Measured against v1's own driver on the same split image (left black,
 * right white), the two are equivalent on white and ours is darker on black:
 *   v1   4G path   black 42.8  white 58.7
 *   ours 4G path   black 33.5  white 58.5
 * (identical camera, crop and exposure). So 1-bit content is driven on the
 * partial waveform for speed (~0.6 s vs ~6 s), and the 4G LUT is used for the
 * slate and for grey work.
 */

#include <stddef.h>
#include <stdint.h>

#include "apps/gallery/gallery_options.h"

int gallery_first_paint(const uint8_t *frame, gallery_wave wave);

/* Best-effort: a debug aid, so a failed write is not a failed session. */
void gallery_save_pbm(const char *path, const uint8_t *frame);

#endif /* GALLERY_PAINT_H */
