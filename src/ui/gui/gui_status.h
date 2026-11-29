#ifndef GUI_STATUS_H
#define GUI_STATUS_H

/* gui_status.h — the device's own vitals for the header bar.
 *
 * Reads what the kernel already knows (no SAM round-trip, no root):
 *   /sys/class/power_supply/<BAT>/capacity   percent, 0..100
 *   /sys/class/power_supply/<BAT>/status     Charging | Discharging | Full
 *   /sys/class/net/<WLAN>/operstate          up | down
 *   getifaddrs(3)                            the IPv4 address, for the header
 *
 * On a host without these files probe() returns -1 and leaves the struct at
 * "unknown", so callers draw nothing rather than inventing a value — a fake
 * battery gauge is worse than none.
 */

typedef struct gui_status {
    int battery_pct; /* 0..100, -1 unknown */
    int charging;    /* 1 when on external power */
    int wifi;        /* 1 link up, 0 down, -1 unknown */
    char ip[16];     /* dotted quad, empty when there is none to show */
} gui_status;

/* 0 when at least one field was read, -1 when nothing is available. */
int gui_status_probe(gui_status *out);

#endif /* GUI_STATUS_H */
