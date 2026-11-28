/* gallery_scan.c — directory listing for the gallery, sorted and filtered.
 *
 * No recursion and no hidden files: the gallery is a flat folder by design, and
 * the panel has no room for a tree UI. Sorting happens on insert, so the list
 * is ordered even when readdir is not.
 */

#include "gallery_scan.h"

#include <ctype.h>
#include <stdio.h>
#include <dirent.h>
#include <string.h>

static int has_image_ext(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (dot == NULL) {
        return 0;
    }
    char ext[8];
    size_t n = strlen(dot);
    if (n >= sizeof(ext)) {
        return 0;
    }
    for (size_t i = 0; i < n; i++) {
        ext[i] = (char)tolower((unsigned char)dot[i]);
    }
    ext[n] = '\0';
    /* PNG is the real target; PPM/BMP are cheap to add here once decoders
     * exist, and listing what cannot be decoded would be a lie. */
    return strcmp(ext, ".png") == 0;
}

const char *gallery_basename(const char *path)
{
    const char *slash = strrchr(path, '/');
    return (slash != NULL) ? slash + 1 : path;
}

int gallery_scan(const char *dir, gallery_list *out)
{
    if (dir == NULL || out == NULL) {
        return -1;
    }
    out->count = 0;
    DIR *d = opendir(dir);
    if (d == NULL) {
        return -1;
    }
    struct dirent *e;
    while ((e = readdir(d)) != NULL && out->count < GALLERY_MAX_ITEMS) {
        if (e->d_name[0] == '.') {
            continue; /* ., .. and hidden files */
        }
        if (!has_image_ext(e->d_name)) {
            continue;
        }
        char path[GALLERY_PATH_MAX];
        const int n = snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        if (n <= 0 || (size_t)n >= sizeof(path)) {
            continue;
        }
        /* insertion sort: keeps the list ordered without a second pass */
        size_t at = out->count;
        while (at > 0 && strcmp(out->paths[at - 1], path) > 0) {
            memcpy(out->paths[at], out->paths[at - 1], GALLERY_PATH_MAX);
            at--;
        }
        memcpy(out->paths[at], path, (size_t)n + 1);
        out->count++;
    }
    closedir(d);
    return 0;
}
