/* menu_buttons.c — the daemon's view of the physical buttons.
 *
 * A translation layer and nothing else: src/ui/input/appkeys owns the UART and the
 * key mapping (shared with the native apps), and this maps app_key back to the
 * daemon's sam_button bit so one state machine serves both the hardware buttons
 * and the web dashboard. The SAM plumbing that used to live here was the second
 * copy of the same code; the gallery had the first.
 */

#include "menu_buttons.h"

#include <stddef.h>

#include "ui/input/appkeys.h"

static menu_key_fn g_fn;
static void *g_ud;
static app_keys *g_keys;

static int key_bit(app_key key)
{
    switch (key) {
    case APP_KEY_UP:
        return 1;
    case APP_KEY_DOWN:
        return 2;
    case APP_KEY_SELECT:
        return 4;
    case APP_KEY_SHUTDOWN:
        return 8;
    default:
        return 0;
    }
}

static void on_key(void *user, app_key key)
{
    (void)user;
    if (g_fn == NULL) {
        return;
    }
    const int bit = key_bit(key);
    if (bit != 0) {
        g_fn(g_ud, bit);
    }
}

int menu_buttons_start(const char *dev, uint32_t baud, menu_key_fn fn, void *ud)
{
    if (dev == NULL || fn == NULL) {
        return -1;
    }
    g_fn = fn;
    g_ud = ud;
    g_keys = app_keys_open(dev, baud, on_key, NULL);
    if (g_keys == NULL) {
        g_fn = NULL;
        g_ud = NULL;
        return -1;
    }
    return 0;
}

void menu_buttons_stop(void)
{
    app_keys_close(g_keys);
    g_keys = NULL;
    g_fn = NULL;
    g_ud = NULL;
}
