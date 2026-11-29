/* einkdrv_baseline.c — the last frame we drove, in a file with a checksum.
 *
 * Format: "EPDB1" + u32 bytes + u32 crc32(frame) + frame. The magic and the size
 * catch a file from a different panel geometry; the CRC catches a half-written
 * one (kill during close, full disk). Any mismatch is treated as "no baseline",
 * because a wrong baseline is worse than a slate: the panel would compute its
 * transition from a page it never showed.
 */

#include "einkdrv_baseline.h"

#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>

#include "codec/wubu_crc32.h"

#define BL_MAGIC "EPDB1"
#define BL_MAGIC_LEN 5
#define BL_HEADER (BL_MAGIC_LEN + 4 + 4)

static const char *const DEFAULT_PATH = "/tmp/eink-baseline.bin";
static const char *g_path_override;

void einkdrv_baseline_set_path(const char *path)
{
    g_path_override = path;
}

const char *einkdrv_baseline_path(void)
{
    if (g_path_override != NULL) {
        return g_path_override;
    }
    const char *env = getenv("EINK_BASELINE_FILE");
    return (env != NULL && env[0] != '\0') ? env : DEFAULT_PATH;
}

static uint32_t crc_of(const uint8_t *frame, size_t bytes)
{
    uint32_t crc = WUBU_CRC32_INIT_STATE;
    crc = wubu_crc32_run(crc, frame, bytes);
    return crc ^ 0xFFFFFFFFu;
}

int einkdrv_baseline_load(uint8_t *frame, size_t bytes)
{
    if (frame == NULL || bytes == 0) {
        return 0;
    }
    FILE *f = fopen(einkdrv_baseline_path(), "rb");
    if (f == NULL) {
        return 0;
    }
    uint8_t header[BL_HEADER];
    int ok = 0;
    if (fread(header, 1, sizeof(header), f) == sizeof(header) &&
        memcmp(header, BL_MAGIC, BL_MAGIC_LEN) == 0) {
        uint32_t declared = 0, stored_crc = 0;
        memcpy(&declared, header + BL_MAGIC_LEN, 4);
        memcpy(&stored_crc, header + BL_MAGIC_LEN + 4, 4);
        /* Exactly our geometry, and the bytes must actually be there: a short file
         * is a truncated write, not a smaller panel.
         *
         * Read into scratch and verify before touching the caller's frame: a failed
         * load must leave the frame exactly as it was, or a caller that check the
         * return value would still be driving a transition from garbage. */
        if (declared == (uint32_t)bytes) {
            uint8_t *scratch = malloc(bytes);
            if (scratch != NULL && fread(scratch, 1, bytes, f) == bytes &&
                crc_of(scratch, bytes) == stored_crc) {
                memcpy(frame, scratch, bytes);
                ok = 1;
            }
            free(scratch);
        }
    }
    fclose(f);
    return ok;
}

void einkdrv_baseline_save(const uint8_t *frame, size_t bytes)
{
    if (frame == NULL || bytes == 0) {
        return;
    }
    /* Write to a temporary and rename: a reader either sees the old baseline or
     * the new one, never a half-written frame. */
    char tmp[256];
    const char *path = einkdrv_baseline_path();
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp)) {
        return;
    }
    FILE *f = fopen(tmp, "wb");
    if (f == NULL) {
        return; /* read-only /tmp: the next session just slates */
    }
    const uint32_t size = (uint32_t)bytes;
    const uint32_t crc = crc_of(frame, bytes);
    int ok = fwrite(BL_MAGIC, 1, BL_MAGIC_LEN, f) == BL_MAGIC_LEN;
    ok = ok && fwrite(&size, 1, 4, f) == 4;
    ok = ok && fwrite(&crc, 1, 4, f) == 4;
    ok = ok && fwrite(frame, 1, bytes, f) == bytes;
    if (fclose(f) != 0 || !ok) {
        remove(tmp);
        return;
    }
    if (rename(tmp, path) != 0) {
        /* Windows refuses rename() onto an existing file; the device's rename
         * replaces it. Remove-then-rename covers both, and the window is one
         * rename wide: a reader either finds the old file or none, never a
         * half-written one, because the new content is already in tmp. */
        remove(path);
        if (rename(tmp, path) != 0) {
            remove(tmp);
        }
    }
}

uint32_t einkdrv_baseline_fingerprint(void)
{
    FILE *f = fopen(einkdrv_baseline_path(), "rb");
    if (f == NULL) {
        return 0;
    }
    uint8_t header[BL_HEADER];
    uint32_t crc = 0;
    if (fread(header, 1, sizeof(header), f) == sizeof(header) &&
        memcmp(header, BL_MAGIC, BL_MAGIC_LEN) == 0) {
        memcpy(&crc, header + BL_MAGIC_LEN + 4, 4);
    }
    fclose(f);
    return crc; /* 0 = nothing usable, and a real frame's CRC is checked anyway */
}

void einkdrv_baseline_invalidate(void)
{
    remove(einkdrv_baseline_path());
}
