/* gui_status.c — battery and link state straight from sysfs.
 *
 * Cheap enough to call on a timer (three small reads, no ioctl), and it keeps
 * the shell out of the SAM protocol: the SAM can wedge, sysfs cannot.
 */

#include "gui_status.h"

#include <stdio.h>
#include <string.h>

#define BAT_GLOB_DIR "/sys/class/power_supply"
#define WLAN_IFACE "wlan0"

static int read_line(const char *path, char *buf, size_t cap)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return -1;
    }
    if (fgets(buf, (int)cap, f) == NULL) {
        fclose(f);
        return -1;
    }
    fclose(f);
    size_t n = strlen(buf);
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) {
        buf[--n] = '\0';
    }
    return 0;
}

/* The first power supply that reports a capacity is the battery; CM4 boards
 * expose BAT0, hat boards sometimes MAX17040_battery, so ask each entry. */
static int probe_battery(gui_status *out)
{
    static const char *known[] = {"BAT0", "BAT1", "MAX17040_battery", "axp20x-battery"};
    char path[128];
    char val[32];
    int got = -1;
    for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
        snprintf(path, sizeof(path), BAT_GLOB_DIR "/%s/capacity", known[i]);
        if (read_line(path, val, sizeof(val)) != 0) {
            continue;
        }
        int pct = 0;
        if (sscanf(val, "%d", &pct) != 1) {
            continue;
        }
        if (pct < 0) pct = 0;
        if (pct > 100) pct = 100;
        out->battery_pct = pct;
        snprintf(path, sizeof(path), BAT_GLOB_DIR "/%s/status", known[i]);
        if (read_line(path, val, sizeof(val)) == 0) {
            out->charging = (strncmp(val, "Charging", 8) == 0 ||
                             strncmp(val, "Full", 4) == 0);
        }
        got = 0;
    }
    return got;
}

static int probe_wifi(gui_status *out)
{
    char path[128];
    char val[32];
    snprintf(path, sizeof(path), "/sys/class/net/%s/operstate", WLAN_IFACE);
    if (read_line(path, val, sizeof(val)) != 0) {
        return -1;
    }
    out->wifi = (strncmp(val, "up", 2) == 0) ? 1 : 0;
    return 0;
}

int gui_status_probe(gui_status *out)
{
    if (out == NULL) {
        return -1;
    }
    out->battery_pct = -1;
    out->charging = 0;
    out->wifi = -1;
    const int b = probe_battery(out);
    const int w = probe_wifi(out);
    return (b == 0 || w == 0) ? 0 : -1;
}
