#ifndef GALLERY_SESSION_H
#define GALLERY_SESSION_H

/* gallery_session.h — one visit to the panel: paint, read buttons, leave.
 *
 * Owns the panel handle and the SAM listener for its whole lifetime, so no
 * other module in the app has to know either exists. Returns 0 on a normal
 * leave and 2 when the panel could not be driven.
 */

#include "apps/gallery/gallery_options.h"
#include "apps/gallery/gallery_scan.h"

int gallery_session(const gallery_list *list, const gallery_opts *o);

#endif /* GALLERY_SESSION_H */
