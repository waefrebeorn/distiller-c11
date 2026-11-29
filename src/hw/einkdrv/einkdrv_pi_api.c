/* einkdrv_pi_api.c — session lifecycle and the flat C ABI the ctypes binding
 * calls. One device process owns the panel from open() to close().
 *
 *   einkdrv_pi_open()   gpiochip lines + spidev + driver, once per session
 *   einkdrv_pi_init()   full init (4G LUT) — boot, or after a real power cycle
 *   einkdrv_pi_init_fast()  partial waveform — the interactive/animation path
 *   display/partial/white_refresh/clear_region  per-frame work
 *   einkdrv_pi_close()  release the line handles so a child app can take over
 *
 * No Python, no per-call state: every function is a thin call into the core
 * with the session handle. Errors return -1 (and print once, at open).
 */

#define _POSIX_C_SOURCE 200809L
#include "einkdrv_pi_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <linux/spi/spidev.h>

pi_transport eink_pi_transport;
static einkdrv *g_drv;

int einkdrv_pi_open(void)
{
    int chip = open("/dev/gpiochip0", O_RDONLY);
    if (chip < 0) {
        fprintf(stderr, "einkdrv_pi_open: gpiochip0: %s\n", strerror(errno));
        return -1;
    }
    eink_pi_transport.gpio.dc_fd =
        eink_pi_gpio_open_line(chip, EINK_PI_DC, 1);
    eink_pi_transport.gpio.rst_fd =
        eink_pi_gpio_open_line(chip, EINK_PI_RST, 1);
    eink_pi_transport.gpio.busy_fd =
        eink_pi_gpio_open_line(chip, EINK_PI_BUSY, 0);
    close(chip);
    if (eink_pi_transport.gpio.dc_fd < 0 || eink_pi_transport.gpio.rst_fd < 0 ||
        eink_pi_transport.gpio.busy_fd < 0) {
        fprintf(stderr, "einkdrv_pi_open: gpio line open failed (%s)\n",
                strerror(errno));
        return -1;
    }

    int fd = open("/dev/spidev0.0", O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "einkdrv_pi_open: spidev open: %s\n", strerror(errno));
        return -1;
    }
    uint8_t mode = SPI_MODE_0;
    uint8_t bits = 8;
    uint32_t speed = EINK_PI_SPI_HZ;
    ioctl(fd, SPI_IOC_WR_MODE, &mode);
    ioctl(fd, SPI_IOC_WR_BITS_PER_WORD, &bits);
    ioctl(fd, SPI_IOC_WR_MAX_SPEED_HZ, &speed);
    eink_pi_transport.spi_fd = fd;

    einkdrv_ops ops = eink_pi_make_ops(&eink_pi_transport);
    g_drv = einkdrv_create(&ops);
    if (g_drv == NULL) {
        fprintf(stderr, "einkdrv_pi_open: create failed\n");
        close(fd);
        eink_pi_transport.spi_fd = -1;
        return -1;
    }
    return 0;
}

/* Release the gpio line handles + spidev so a child process can open the panel
 * (used during app hand-off). Idempotent. The panel stays powered. */
int einkdrv_pi_close(void)
{
    if (g_drv != NULL) {
        einkdrv_free(g_drv);
        g_drv = NULL;
    }
    if (eink_pi_transport.gpio.dc_fd > 0) {
        close(eink_pi_transport.gpio.dc_fd);
        eink_pi_transport.gpio.dc_fd = -1;
    }
    if (eink_pi_transport.gpio.rst_fd > 0) {
        close(eink_pi_transport.gpio.rst_fd);
        eink_pi_transport.gpio.rst_fd = -1;
    }
    if (eink_pi_transport.gpio.busy_fd > 0) {
        close(eink_pi_transport.gpio.busy_fd);
        eink_pi_transport.gpio.busy_fd = -1;
    }
    if (eink_pi_transport.spi_fd > 0) {
        close(eink_pi_transport.spi_fd);
        eink_pi_transport.spi_fd = -1;
    }
    return 0;
}

int einkdrv_pi_init(void) { return g_drv ? einkdrv_init(g_drv) : -1; }
int einkdrv_pi_init_fast(void) { return g_drv ? einkdrv_init_fast(g_drv) : -1; }
int einkdrv_pi_boot(void) { return g_drv ? einkdrv_boot(g_drv) : -1; }

/* PLL frame-rate override (0x30). Default from the v1 LUT is 0x09 (~44Hz). */
int einkdrv_pi_set_pll(uint8_t pll)
{
    return g_drv ? einkdrv_set_pll(g_drv, pll) : -1;
}

int einkdrv_pi_has_baseline(void)
{
    return einkdrv_has_baseline(g_drv);
}

int einkdrv_pi_display(const uint8_t *frame)
{
    return g_drv ? einkdrv_display(g_drv, frame) : -1;
}

int einkdrv_pi_display_partial(const uint8_t *frame)
{
    return g_drv ? einkdrv_display_partial(g_drv, frame) : -1;
}

int einkdrv_pi_set_rearm(int enabled)
{
    return g_drv ? einkdrv_set_rearm(g_drv, enabled) : -1;
}

int einkdrv_pi_set_full_interval(int interval)
{
    return g_drv ? einkdrv_set_full_interval(g_drv, interval) : -1;
}

int einkdrv_pi_refresh_quality(const uint8_t *frame)
{
    return g_drv ? einkdrv_refresh_quality(g_drv, frame) : -1;
}

int einkdrv_pi_white_refresh(void)
{
    return g_drv ? einkdrv_white_refresh(g_drv) : -1;
}

int einkdrv_pi_clear_region(int x0, int y0, int w, int h)
{
    return g_drv ? einkdrv_clear_region(g_drv, x0, y0, w, h) : -1;
}

int einkdrv_pi_sleep(void) { return g_drv ? einkdrv_sleep(g_drv) : -1; }
