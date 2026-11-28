/* i2c_probe.c — read the fuel gauge registers on a given I2C bus.
 *
 * The v1 SDK talks to a BQ27xxx-class gauge at 0x55 over I2C (SDA 24 / SCL 25).
 * This prints the handful of registers worth knowing so the header gauge can be
 * driven by a measured truth instead of a guess about which register holds the
 * state of charge.
 */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>

static int rd_word(int fd, int reg, int *out)
{
    unsigned char w = (unsigned char)reg;
    unsigned char r[2] = {0, 0};
    struct i2c_msg msgs[2] = {
        {.addr = 0x55, .flags = 0, .len = 1, .buf = &w},
        {.addr = 0x55, .flags = I2C_M_RD, .len = 2, .buf = r},
    };
    struct i2c_rdwr_ioctl_data d = {.msgs = msgs, .nmsgs = 2};
    if (ioctl(fd, I2C_RDWR, &d) < 0) {
        return -1;
    }
    *out = (r[0] << 8) | r[1];
    return 0;
}

int main(int argc, char **argv)
{
    for (int a = 1; a < argc; a++) {
        char path[32];
        snprintf(path, sizeof(path), "/dev/i2c-%s", argv[a]);
        int fd = open(path, O_RDWR);
        if (fd < 0) {
            printf("bus %s: cannot open\n", argv[a]);
            continue;
        }
        if (ioctl(fd, I2C_SLAVE, 0x55) < 0) {
            printf("bus %s: no 0x55\n", argv[a]);
            close(fd);
            continue;
        }
        static const int regs[] = {0x00, 0x02, 0x04, 0x06, 0x0C, 0x2C, 0x3C, 0x3E};
        static const char *names[] = {"control", "temp", "voltage", "flags",
                                      "remaining_mAh", "soc?", "soc_3C", "soc_3E"};
        int ok = 0;
        for (size_t i = 0; i < sizeof(regs) / sizeof(regs[0]); i++) {
            int v = 0;
            if (rd_word(fd, regs[i], &v) == 0 && v != 0xFFFF && v != 0x0000) {
                printf("bus %s reg 0x%02X %-14s = %d\n", argv[a], regs[i], names[i], v);
                ok++;
            }
        }
        if (!ok) {
            printf("bus %s: 0x55 silent\n", argv[a]);
        }
        close(fd);
    }
    return 0;
}
