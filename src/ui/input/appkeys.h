#ifndef APPKEYS_H
#define APPKEYS_H

/* appkeys.h — the SAM buttons as app keys, for every native panel app.
 *
 * There were two copies of "open the UART, map the bitmask to a key, log the
 * first few info lines" — one in the gallery, one in the menu daemon's button
 * adapter — and every new app would have made a third. This is that mapping, once.
 *
 * The protocol itself (framing, digit-line decode) stays in src/hw/sam; this only
 * decides what a key *is* for an app.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum app_key {
    APP_KEY_NONE = 0,
    APP_KEY_UP,
    APP_KEY_DOWN,
    APP_KEY_SELECT,
    APP_KEY_SHUTDOWN
} app_key;

/* One callback per key in the state bitmask (a simultaneous press delivers both,
 * in ascending order, which is what the daemon's row-by-row walk expects). */
typedef void (*app_key_fn)(void *user, app_key key);

typedef struct app_keys app_keys;

/* Opens and starts the UART monitor. Returns NULL when the device is missing or
 * the port cannot be configured — an app can then run view-only. */
app_keys *app_keys_open(const char *device, uint32_t baud, app_key_fn fn, void *user);

/* Stop the monitor and close the port. Safe on NULL. */
void app_keys_close(app_keys *keys);

#ifdef __cplusplus
}
#endif

#endif /* APPKEYS_H */
