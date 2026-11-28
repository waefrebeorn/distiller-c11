/* drv_stream.c — behaviour oracle for the einkdrv split.
 *
 * Runs a fixed script through the driver against a recording ops table and
 * prints a hash of the exact (DC, SPI) stream it emitted plus the delay totals.
 * Run it against any two source sets: identical output means the refactor
 * changed nothing observable on the wire.
 *
 * The recording half is drv_stream_rec.c; this file is the script. The script is
 * deliberately boring — init, two frames, an unchanged frame, a white refresh, a
 * windowed write, a region clear, sleep — because it has to stay stable for the
 * hash to mean anything.
 *
 * Build (either source set):
 *   gcc -std=c11 -O2 -Isrc -Itools -o build/drv_stream tools/drv_stream.c \
 *       tools/drv_stream_rec.c <einkdrv TUs>
 * Usage: drv_stream [expected-hash]   (exit 1 when the hash moved)
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "drv_stream_rec.h"
#include "hw/einkdrv/einkdrv.h"

/* Deterministic test frames: text-like bands, so dirty rows are sparse. */
static void frame_a(uint8_t *f)
{
    memset(f, 0xFF, EPD_FRAME_BYTES);
    for (int y = 40; y < 120; y++) {
        for (int x = 8; x < 232; x += 4) {
            f[y * EPD_ROW_BYTES + (x >> 3)] &= (uint8_t)~(1u << (7 - (x & 7)));
        }
    }
}

static void frame_b(uint8_t *f)
{
    memset(f, 0xFF, EPD_FRAME_BYTES);
    for (int y = 40; y < 120; y++) {
        for (int x = 16; x < 200; x += 3) {
            f[y * EPD_ROW_BYTES + (x >> 3)] &= (uint8_t)~(1u << (7 - (x & 7)));
        }
    }
}

/* One script step: run it, print its byte count, fold its slice into the hash. */
#define STEP(label, call)                                                      \
    do {                                                                       \
        mark = ds_rec_count();                                                 \
        rc = (call);                                                           \
        printf("%-11s rc=%d bytes=%zu\n", label, rc, ds_rec_count() - mark);   \
        h = ds_rec_hash(h, mark, ds_rec_count());                              \
    } while (0)

int main(int argc, char **argv)
{
    ds_rec_reset();
    einkdrv_ops ops;
    ds_rec_ops(&ops);

    uint8_t a[EPD_FRAME_BYTES], b[EPD_FRAME_BYTES];
    frame_a(a);
    frame_b(b);

    einkdrv *d = einkdrv_create(&ops);
    if (d == NULL) {
        fprintf(stderr, "create failed\n");
        return 1;
    }
    uint64_t h = 1469598103934665603ULL;
    size_t mark;
    int rc;

    STEP("init", einkdrv_init(d));
    STEP("display A", einkdrv_display(d, a));
    STEP("partial B", einkdrv_display_partial(d, b));
    STEP("partial B'", einkdrv_display_partial(d, b)); /* unchanged: no traffic */
    STEP("white", einkdrv_white_refresh(d));
    STEP("window A", einkdrv_display_window(d, a, 8, 40, 232, 120));
    STEP("clear reg", einkdrv_clear_region(d, 0, 0, 240, 32));
    STEP("sleep", einkdrv_sleep(d));

    einkdrv_free(d);
    printf("delays_ms=%ld total_bytes=%zu\n", ds_rec_delays(), ds_rec_count());
    printf("stream_hash=0x%016llx\n", (unsigned long long)h);

    /* Optional oracle mode: drv_stream 0xa45ed1b5a2530c3c
     * tools/host-tests.sh passes the expected hash, so no refactor of the driver
     * TUs can change the wire stream without failing the suite. */
    if (argc > 1) {
        const unsigned long long want = strtoull(argv[1], NULL, 16);
        if (want != h) {
            printf("FAIL: stream hash changed (want 0x%016llx)\n", want);
            return 1;
        }
        printf("drv_stream: ALL PASS\n");
    }
    return 0;
}
