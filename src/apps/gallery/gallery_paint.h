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
 * The waveform choice is not cosmetic: 1-bit content painted from a black
 * baseline on the 4G LUT reaches white ~50 instead of ~76, which reads on the
 * device as a grey page (see the eink drive-truth reference).
 */

#include <stddef.h>
#include <stdint.h>

#include "apps/gallery/gallery_options.h"

int gallery_first_paint(const uint8_t *frame, gallery_wave wave);

/* Best-effort: a debug aid, so a failed write is not a failed session. */
void gallery_save_pbm(const char *path, const uint8_t *frame);

#endif /* GALLERY_PAINT_H */
