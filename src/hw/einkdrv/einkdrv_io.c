/* einkdrv_io.c — byte-level I/O: the only place the DC line is set.
 *
 * The UC8253 speaks one register language: a byte with DC low is a command, a
 * byte with DC high is data for the last command, and BUSY high means the
 * controller is still driving the glass. Everything else in the driver calls
 * these four functions and never touches d->ops directly, so the rule cannot be
 * re-implemented slightly differently in a new file.
 */

#include "einkdrv_internal.h"

int einkdrv__cmd(einkdrv *d, uint8_t cmd)
{
    if (d->ops.gpio_dc != NULL && d->ops.gpio_dc(d->ops.user, 0) != 0) {
        return -1;
    }
    return d->ops.spi_write(d->ops.user, cmd);
}

int einkdrv__data(einkdrv *d, uint8_t data)
{
    if (d->ops.gpio_dc != NULL && d->ops.gpio_dc(d->ops.user, 1) != 0) {
        return -1;
    }
    return d->ops.spi_write(d->ops.user, data);
}

int einkdrv__block(einkdrv *d, const uint8_t *buf, size_t n)
{
    if (buf == NULL) {
        return -1;
    }
    if (d->ops.gpio_dc != NULL && d->ops.gpio_dc(d->ops.user, 1) != 0) {
        return -1;
    }
    for (size_t i = 0; i < n; ++i) {
        if (d->ops.spi_write(d->ops.user, buf[i]) != 0) {
            return -1;
        }
    }
    return 0;
}

/* Block until the controller releases BUSY. A driver with no BUSY line (the
 * host fakes) returns immediately rather than spinning forever. */
void einkdrv__busy_wait(einkdrv *d)
{
    if (d->ops.gpio_busy == NULL) {
        return;
    }
    while (d->ops.gpio_busy(d->ops.user) == 0) {
        d->ops.delay_ms(d->ops.user, 10);
    }
}
