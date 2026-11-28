#ifndef GALLERY_SCAN_H
#define GALLERY_SCAN_H

/* gallery_scan.h — which files the gallery can show.
 *
 * One pass over a directory, sorted by name so the order is stable across
 * boots (v1 used sorted(os.listdir) and the user navigates by position, so
 * unstable order would feel like the panel lost their place).
 *
 * Extensions are matched case-insensitively; only formats the decoder actually
 * handles are listed, because a row that fails to open is worse than a row that
 * is not there.
 */

#include <stddef.h>

#define GALLERY_MAX_ITEMS 64
#define GALLERY_PATH_MAX 256

typedef struct {
    char paths[GALLERY_MAX_ITEMS][GALLERY_PATH_MAX];
    size_t count;
} gallery_list;

/* 0 on success (even with count == 0), -1 when the directory cannot be read. */
int gallery_scan(const char *dir, gallery_list *out);

/* Basename of a path, for the item label. */
const char *gallery_basename(const char *path);

#endif /* GALLERY_SCAN_H */
