/* einkdrv_pi_gpio.c — the physical layer: gpiochip line handles + spidev.
 *
 * Everything here is Linux-only kernel ABI. No panel knowledge: it turns
 * "set DC low", "write a byte", "read BUSY" into ioctls and hands the driver
 * core an ops vtable (the core is transport-injected so tests can record).
 *
 * GPIO uses the char-device ABI (/dev/gpiochip0) rather than sysfs export,
 * which is disabled on this kernel; this is the same path RPi.GPIO takes.
 */

#define _POSIX_C_SOURCE 200809L
#include "einkdrv_pi_internal.h"

#include <fcntl.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#include <linux/gpio.h>
#include <linux/spi/spidev.h>

int eink_pi_gpio_open_line(int chip_fd, unsigned offset, int is_output)
{
    struct gpiohandle_request req;
    memset(&req, 0, sizeof(req));
    req.lineoffsets[0] = offset;
    req.flags = is_output ? GPIOHANDLE_REQUEST_OUTPUT : GPIOHANDLE_REQUEST_INPUT;
    req.default_values[0] = 1; /* RST idle high */
    req.lines = 1;
    strncpy(req.consumer_label, "einkdrv", sizeof(req.consumer_label) - 1);
    if (ioctl(chip_fd, GPIO_GET_LINEHANDLE_IOCTL, &req) < 0) {
        return -1;
    }
    return req.fd;
}

int eink_pi_gpio_write_line(int fd, int level)
{
    struct gpiohandle_data data;
    memset(&data, 0, sizeof(data));
    data.values[0] = level ? 1 : 0;
    return ioctl(fd, GPIOHANDLE_SET_LINE_VALUES_IOCTL, &data);
}

int eink_pi_gpio_read_line(int fd)
{
    struct gpiohandle_data data;
    memset(&data, 0, sizeof(data));
    if (ioctl(fd, GPIOHANDLE_GET_LINE_VALUES_IOCTL, &data) < 0) {
        return -1;
    }
    return data.values[0];
}

int eink_pi_spi_write(pi_transport *t, uint8_t byte)
{
    struct spi_ioc_transfer x;
    memset(&x, 0, sizeof(x));
    x.tx_buf = (unsigned long)&byte;
    x.len = 1;
    x.speed_hz = EINK_PI_SPI_HZ;
    x.bits_per_word = 8;
    return ioctl(t->spi_fd, SPI_IOC_MESSAGE(1), &x) < 0 ? -1 : 0;
}

/* --- ops callbacks ------------------------------------------------------ */

static int t_spi_write(void *u, uint8_t b)
{
    return eink_pi_spi_write((pi_transport *)u, b);
}

static int t_gpio_dc(void *u, int level)
{
    pi_transport *t = (pi_transport *)u;
    return eink_pi_gpio_write_line(t->gpio.dc_fd, level);
}

static int t_gpio_rst(void *u, int level)
{
    pi_transport *t = (pi_transport *)u;
    return eink_pi_gpio_write_line(t->gpio.rst_fd, level);
}

static int t_gpio_busy(void *u)
{
    pi_transport *t = (pi_transport *)u;
    return eink_pi_gpio_read_line(t->gpio.busy_fd);
}

static void t_delay_ms(void *u, uint32_t ms)
{
    (void)u;
    struct timespec ts = {.tv_sec = ms / 1000,
                          .tv_nsec = (long)(ms % 1000) * 1000000L};
    nanosleep(&ts, NULL);
}

einkdrv_ops eink_pi_make_ops(pi_transport *t)
{
    einkdrv_ops o;
    memset(&o, 0, sizeof(o));
    o.spi_write = t_spi_write;
    o.gpio_dc = t_gpio_dc;
    o.gpio_rst = t_gpio_rst;
    o.gpio_busy = t_gpio_busy;
    o.delay_ms = t_delay_ms;
    o.user = t;
    return o;
}
