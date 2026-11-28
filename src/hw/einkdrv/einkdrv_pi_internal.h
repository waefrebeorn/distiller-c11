#ifndef EINKDRV_PI_INTERNAL_H
#define EINKDRV_PI_INTERNAL_H

/* einkdrv_pi_internal.h — private to src/hw/einkdrv/ device transport.
 *
 * File map:
 *   einkdrv_pi_gpio.c  /dev/gpiochip0 line handles, spidev byte writes, the
 *                      ops vtable, the one global transport
 *   einkdrv_pi_api.c   open/close + the flat C ABI the ctypes binding calls
 *   src/eink/eink_pi.c the render-pipeline ABI (gray/rgb -> packed)
 */

#include <stdint.h>

#include "einkdrv.h"

/* BCM line assignment for the Distiller One panel. */
#define EINK_PI_DC 6u
#define EINK_PI_RST 13u
#define EINK_PI_BUSY 9u
#define EINK_PI_SPI_HZ 30000000u

typedef struct {
    int dc_fd;   /* line-handle fds from GPIO_GET_LINEHANDLE_IOCTL */
    int rst_fd;
    int busy_fd;
} gpio_state;

typedef struct {
    int spi_fd;
    gpio_state gpio;
} pi_transport;

/* the single panel transport (owned by einkdrv_pi_api.c) */
extern pi_transport eink_pi_transport;

/* --- gpio/spi primitives (einkdrv_pi_gpio.c) --- */
int eink_pi_gpio_open_line(int chip_fd, unsigned offset, int is_output);
int eink_pi_gpio_write_line(int fd, int level);
int eink_pi_gpio_read_line(int fd);
int eink_pi_spi_write(pi_transport *t, uint8_t byte);

/* Build the injected ops vtable over a transport. */
einkdrv_ops eink_pi_make_ops(pi_transport *t);

#endif /* EINKDRV_PI_INTERNAL_H */
