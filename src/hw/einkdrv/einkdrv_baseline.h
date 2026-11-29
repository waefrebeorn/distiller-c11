#ifndef EINKDRV_BASELINE_H
#define EINKDRV_BASELINE_H

/* einkdrv_baseline.h — what the glass holds, remembered across processes.
 *
 * The panel is single-owner, so an app launch means: daemon releases the panel,
 * child paints, daemon takes it back. Each process opens a *new* driver whose
 * baseline is a guess, and a guess costs a 6-second white slate to erase — once at
 * the start of every app and again when the menu comes back.
 *
 * The fix is to remember the truth. Every successful drive writes the frame it
 * just sent to a small cache file; a new session loads it and starts with the
 * baseline the panel actually has, so the partial transition is computed correctly
 * and no slate is needed. If the cache is missing, stale in size, or fails its
 * checksum, the session starts without a baseline and callers must slate — that is
 * what boot is for.
 *
 * Path: $EINK_BASELINE_FILE, else /tmp/eink-baseline.bin.
 */

#include <stddef.h>
#include <stdint.h>

/* 1 when a valid baseline of exactly `bytes` was loaded into frame. Never leaves
 * frame partially written on failure. */
int einkdrv_baseline_load(uint8_t *frame, size_t bytes);

/* Best effort: an unwritable cache costs a slate later, never a failed drive. */
void einkdrv_baseline_save(const uint8_t *frame, size_t bytes);

/* The path in use, for logs and tests. */
const char *einkdrv_baseline_path(void);

/* The frame CRC the cache currently holds, or 0 when there is no usable cache.
 * A parent records this before handing the panel to a child and checks it after:
 * unchanged means the child did not drive the panel through this driver (a v1
 * python app, say), so the baseline describes a page the glass no longer shows and
 * must not be trusted. Comparing the frame itself, not a timestamp, means a child
 * that drove the *same* frame still counts as having driven it. */
uint32_t einkdrv_baseline_fingerprint(void);

/* Drop the cache: the next session starts with no baseline and slates. */
void einkdrv_baseline_invalidate(void);

/* Override the path (tests, or a per-user cache). Pass NULL to go back to the
 * environment/default. The pointer is kept, so pass something long-lived. */
void einkdrv_baseline_set_path(const char *path);

#endif /* EINKDRV_BASELINE_H */
