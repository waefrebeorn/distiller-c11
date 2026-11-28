#ifndef BADAPPLE_FRAMES_H
#define BADAPPLE_FRAMES_H

/* badapple_frames.h — find, sort and load packed .bin frames for the player.
 *
 * A separate TU from the playback loop because this half is filesystem work with
 * its own failure modes (empty directory, short read, unreadable file) and it is
 * the half that can be tested without a panel. Frames are loaded up front on
 * purpose: the tool exists to time the panel, not the filesystem.
 */

#include <stddef.h>
#include <stdint.h>

#define BADAPPLE_MAX_FRAMES 4096

typedef struct {
    uint8_t *data;  /* count * frame_bytes, contiguous */
    size_t count;
    size_t frame_bytes;
} badapple_set;

/* Scan `dir` for *.bin, sort by name, load at most max_frames (0 = all).
 * Returns 0 on success and fills `set`; on failure returns -1 with a reason
 * already printed, and leaves `set` empty. Caller frees with badapple_set_free. */
int badapple_load(const char *dir, long max_frames, size_t frame_bytes,
                  badapple_set *set);

void badapple_set_free(badapple_set *set);

#endif /* BADAPPLE_FRAMES_H */
