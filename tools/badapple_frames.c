/* badapple_frames.c — the frame source for the Bad Apple panel player.
 *
 * Sorted by name because the frames are numbered and order is the animation;
 * loaded up front because the measurement is the panel's refresh time, and a
 * read() in the timing loop would be measuring the SD card.
 */

#define _POSIX_C_SOURCE 200809L

#include "badapple_frames.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static int has_bin_ext(const char *name)
{
    const size_t len = strlen(name);
    return len > 4 && strcmp(name + len - 4, ".bin") == 0;
}

void badapple_set_free(badapple_set *set)
{
    if (set != NULL) {
        free(set->data);
        set->data = NULL;
        set->count = 0;
    }
}

int badapple_load(const char *dir, long max_frames, size_t frame_bytes,
                  badapple_set *set)
{
    if (dir == NULL || set == NULL || frame_bytes == 0) {
        return -1;
    }
    set->data = NULL;
    set->count = 0;
    set->frame_bytes = frame_bytes;

    DIR *d = opendir(dir);
    if (d == NULL) {
        fprintf(stderr, "cannot open %s\n", dir);
        return -1;
    }
    char *names[BADAPPLE_MAX_FRAMES];
    size_t n = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && n < BADAPPLE_MAX_FRAMES) {
        if (!has_bin_ext(de->d_name)) {
            continue;
        }
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", dir, de->d_name);
        names[n] = strdup(path);
        if (names[n] != NULL) {
            n++;
        }
    }
    closedir(d);
    if (n == 0) {
        fprintf(stderr, "no .bin frames in %s\n", dir);
        return -1;
    }
    qsort(names, n, sizeof(names[0]), cmp_str);
    if (max_frames > 0 && (size_t)max_frames < n) {
        n = (size_t)max_frames;
    }

    uint8_t *frames = malloc(n * frame_bytes);
    if (frames == NULL) {
        fprintf(stderr, "alloc failed for %zu frames\n", n);
        for (size_t i = 0; i < n; i++) {
            free(names[i]);
        }
        return -1;
    }
    size_t loaded = 0;
    for (size_t i = 0; i < n; i++) {
        FILE *f = fopen(names[i], "rb");
        if (f != NULL) {
            const size_t rd = fread(frames + loaded * frame_bytes, 1, frame_bytes, f);
            fclose(f);
            if (rd == frame_bytes) {
                loaded++;
            } else {
                fprintf(stderr, "short frame %s (%zu bytes)\n", names[i], rd);
            }
        }
        free(names[i]);
    }
    if (loaded == 0) {
        fprintf(stderr, "no valid frames loaded\n");
        free(frames);
        return -1;
    }
    fprintf(stderr, "loaded %zu frames from %s\n", loaded, dir);
    set->data = frames;
    set->count = loaded;
    return 0;
}
