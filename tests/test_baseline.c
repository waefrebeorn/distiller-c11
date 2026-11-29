/* test_baseline.c — the frame cache: a wrong baseline is worse than no baseline.
 *
 * A session that loads a baseline it cannot trust will drive a transition from a
 * page the panel never showed, which lands as a dark, half-driven page. So the
 * cases that matter are the refusals, not the happy path: a truncated file, a
 * corrupt byte, and a frame from a different geometry must all read as "no
 * baseline" rather than as a plausible page.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "hw/einkdrv/einkdrv_baseline.h"

static int failures;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            printf("FAIL: %s\n", msg);                                         \
            failures++;                                                        \
        }                                                                      \
    } while (0)

#define N 4096 /* a stand-in for EPD_FRAME_BYTES: the cache is size-agnostic */

static void fill(uint8_t *buf, size_t n, uint8_t seed)
{
    for (size_t i = 0; i < n; ++i) {
        buf[i] = (uint8_t)(seed + (uint8_t)(i * 7));
    }
}

int main(void)
{
    char path[] = "/tmp/baseline_test_XXXXXX";
    const int fd = mkstemp(path);
    if (fd < 0) {
        printf("test_baseline: cannot create a temp file\n");
        return 1;
    }
    close(fd);
    unlink(path);
    einkdrv_baseline_set_path(path);

    uint8_t src[N];
    uint8_t dst[N];
    fill(src, N, 0x11);

    /* no cache yet: the caller must slate */
    memset(dst, 0xAA, N);
    CHECK(einkdrv_baseline_load(dst, N) == 0, "no cache reads as no baseline");
    CHECK(dst[0] == 0xAA, "a failed load does not touch the frame");

    /* round trip */
    einkdrv_baseline_save(src, N);
    memset(dst, 0, N);
    CHECK(einkdrv_baseline_load(dst, N) == 1, "saved baseline loads");
    CHECK(memcmp(dst, src, N) == 0, "baseline bytes are exact");

    /* wrong geometry is refused, not truncated */
    CHECK(einkdrv_baseline_load(dst, N - 16) == 0, "smaller request refused");
    CHECK(einkdrv_baseline_load(dst, N + 16) == 0, "larger request refused");

    /* one flipped byte must fail the checksum */
    {
        FILE *f = fopen(path, "r+b");
        CHECK(f != NULL, "cache reopened for corruption");
        if (f != NULL) {
            long pos = 0;
            fseek(f, 0, SEEK_END);
            pos = ftell(f);
            fseek(f, pos - 8, SEEK_SET); /* inside the frame, not the header */
            const int b = fgetc(f);
            fseek(f, pos - 8, SEEK_SET);
            fputc(b ^ 0xFF, f);
            fclose(f);
        }
        memset(dst, 0x55, N);
        CHECK(einkdrv_baseline_load(dst, N) == 0, "corrupt baseline refused");
        CHECK(dst[0] == 0x55, "corrupt load leaves the frame alone");
    }

    /* a truncated file (killed mid-write, full disk) is refused. Written by hand
     * rather than with truncate(), which not every host provides. */
    einkdrv_baseline_save(src, N); /* a good cache, then truncate it */
    if (einkdrv_baseline_load(dst, N) == 0) {
        CHECK(0, "baseline should load before the truncation case");
    }
    {
        FILE *in = fopen(path, "rb");
        long total = 0;
        if (in != NULL) {
            fseek(in, 0, SEEK_END);
            total = ftell(in);
            fseek(in, 0, SEEK_SET);
            uint8_t *copy = malloc((size_t)total);
            if (copy != NULL && fread(copy, 1, (size_t)total, in) == (size_t)total) {
                FILE *out = fopen(path, "wb");
                if (out != NULL) {
                    fwrite(copy, 1, (size_t)total / 2, out);
                    fclose(out);
                }
            }
            free(copy);
            fclose(in);
        }
        CHECK(total > 0, "cache file present for the truncation case");
        CHECK(einkdrv_baseline_load(dst, N) == 0, "truncated baseline refused");
    }

    unlink(path);
    einkdrv_baseline_set_path(NULL);

    if (failures == 0) {
        printf("test_baseline: ALL PASS\n");
        return 0;
    }
    printf("test_baseline: %d FAILURES\n", failures);
    return 1;
}
