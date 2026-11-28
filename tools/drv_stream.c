/* drv_stream.c — behaviour oracle for the einkdrv split.
 *
 * Records the exact (DC level, SPI byte) stream the driver emits for a fixed
 * script and prints a hash plus the delay totals. Run it against the
 * monolithic einkdrv.c and against the split TUs: identical output means the
 * refactor changed nothing observable on the wire.
 *
 * Build (either source set):
 *   gcc -std=c11 -O2 -Isrc -o build/drv_stream tools/drv_stream.c <einkdrv TUs>
 * Usage: drv_stream
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hw/einkdrv/einkdrv.h"

#define MAX_EVENTS (8u * EPD_FRAME_BYTES + 8192u)

static uint8_t dc_events[MAX_EVENTS];
static uint8_t spi_events[MAX_EVENTS];
static size_t n_events;
static int dc_level = -1;
static long delays_ms;

static int spi_rec(void *u, uint8_t b)
{
    (void)u;
    if (n_events < MAX_EVENTS) {
        dc_events[n_events] = (uint8_t)(dc_level < 0 ? 0 : dc_level);
        spi_events[n_events] = b;
        n_events++;
    }
    return 0;
}
static int dc_rec(void *u, int l) { (void)u; dc_level = l; return 0; }
static int rst_rec(void *u, int l) { (void)u; (void)l; return 0; }
static int busy_rec(void *u) { (void)u; return 1; }
static void delay_rec(void *u, uint32_t ms) { (void)u; delays_ms += (long)ms; }

static uint64_t fnv1a(uint64_t h, const void *p, size_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    for (size_t i = 0; i < n; i++) {
        h ^= b[i];
        h *= 1099511628211ULL;
    }
    return h;
}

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

int main(int argc, char **argv)
{
    einkdrv_ops ops = {
        .spi_write = spi_rec,
        .gpio_dc = dc_rec,
        .gpio_rst = rst_rec,
        .gpio_busy = busy_rec,
        .delay_ms = delay_rec,
        .user = NULL,
    };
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

    /* 1 init */
    mark = n_events;
    int rc = einkdrv_init(d);
    printf("init        rc=%d bytes=%zu\n", rc, n_events - mark);
    h = fnv1a(h, dc_events + mark, n_events - mark);
    h = fnv1a(h, spi_events + mark, n_events - mark);

    /* 2 display A */
    mark = n_events;
    rc = einkdrv_display(d, a);
    printf("display A   rc=%d bytes=%zu\n", rc, n_events - mark);
    h = fnv1a(h, dc_events + mark, n_events - mark);
    h = fnv1a(h, spi_events + mark, n_events - mark);

    /* 3 partial B (dirty) */
    mark = n_events;
    rc = einkdrv_display_partial(d, b);
    printf("partial B   rc=%d bytes=%zu\n", rc, n_events - mark);
    h = fnv1a(h, dc_events + mark, n_events - mark);
    h = fnv1a(h, spi_events + mark, n_events - mark);

    /* 4 partial B again (unchanged -> no traffic) */
    mark = n_events;
    rc = einkdrv_display_partial(d, b);
    printf("partial B'  rc=%d bytes=%zu\n", rc, n_events - mark);
    h = fnv1a(h, dc_events + mark, n_events - mark);
    h = fnv1a(h, spi_events + mark, n_events - mark);

    /* 5 white refresh */
    mark = n_events;
    rc = einkdrv_white_refresh(d);
    printf("white       rc=%d bytes=%zu\n", rc, n_events - mark);
    h = fnv1a(h, dc_events + mark, n_events - mark);
    h = fnv1a(h, spi_events + mark, n_events - mark);

    /* 6 windowed display of A */
    mark = n_events;
    rc = einkdrv_display_window(d, a, 8, 40, 232, 120);
    printf("window A    rc=%d bytes=%zu\n", rc, n_events - mark);
    h = fnv1a(h, dc_events + mark, n_events - mark);
    h = fnv1a(h, spi_events + mark, n_events - mark);

    /* 7 clear region + sleep */
    mark = n_events;
    rc = einkdrv_clear_region(d, 0, 0, 240, 32);
    printf("clear reg   rc=%d bytes=%zu\n", rc, n_events - mark);
    h = fnv1a(h, dc_events + mark, n_events - mark);
    h = fnv1a(h, spi_events + mark, n_events - mark);

    mark = n_events;
    rc = einkdrv_sleep(d);
    printf("sleep       rc=%d bytes=%zu\n", rc, n_events - mark);
    h = fnv1a(h, dc_events + mark, n_events - mark);
    h = fnv1a(h, spi_events + mark, n_events - mark);

    einkdrv_free(d);
    printf("delays_ms=%ld total_bytes=%zu\n", delays_ms, n_events);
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
