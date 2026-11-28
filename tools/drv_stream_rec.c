/* drv_stream_rec.c — capture the driver's SPI/DC stream into memory.
 *
 * Nothing here talks to a panel: it is the fake ops table plus two arrays. The
 * hash is FNV-1a over DC levels then SPI bytes for a slice of the recording,
 * which is what makes "the wire did not change" a number instead of a claim.
 */

#include "drv_stream_rec.h"

#include <string.h>

#define DS_MAX_EVENTS (8u * EPD_FRAME_BYTES + 8192u)

static uint8_t dc_events[DS_MAX_EVENTS];
static uint8_t spi_events[DS_MAX_EVENTS];
static size_t n_events;
static int dc_level = -1;
static long delays_ms;

static int spi_rec(void *u, uint8_t b)
{
    (void)u;
    if (n_events < DS_MAX_EVENTS) {
        dc_events[n_events] = (uint8_t)(dc_level < 0 ? 0 : dc_level);
        spi_events[n_events] = b;
        n_events++;
    }
    return 0;
}

static int dc_rec(void *u, int l)
{
    (void)u;
    dc_level = l;
    return 0;
}

static int rst_rec(void *u, int l)
{
    (void)u;
    (void)l;
    return 0;
}

static int busy_rec(void *u)
{
    (void)u;
    return 1; /* always ready: no hardware, no waiting */
}

static void delay_rec(void *u, uint32_t ms)
{
    (void)u;
    delays_ms += (long)ms;
}

void ds_rec_reset(void)
{
    memset(dc_events, 0, sizeof(dc_events));
    memset(spi_events, 0, sizeof(spi_events));
    n_events = 0;
    dc_level = -1;
    delays_ms = 0;
}

void ds_rec_ops(einkdrv_ops *ops)
{
    if (ops == NULL) {
        return;
    }
    memset(ops, 0, sizeof(*ops));
    ops->spi_write = spi_rec;
    ops->gpio_dc = dc_rec;
    ops->gpio_rst = rst_rec;
    ops->gpio_busy = busy_rec;
    ops->delay_ms = delay_rec;
    ops->user = NULL;
}

size_t ds_rec_count(void)
{
    return n_events;
}

long ds_rec_delays(void)
{
    return delays_ms;
}

uint64_t ds_rec_hash(uint64_t h, size_t from, size_t to)
{
    if (to > n_events) {
        to = n_events;
    }
    if (from > to) {
        from = to;
    }
    for (size_t i = from; i < to; i++) {
        h ^= dc_events[i];
        h *= 1099511628211ULL;
    }
    for (size_t i = from; i < to; i++) {
        h ^= spi_events[i];
        h *= 1099511628211ULL;
    }
    return h;
}
