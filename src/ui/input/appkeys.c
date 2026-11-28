/* appkeys.c — SAM bitmask to app keys, and nothing else.
 *
 * Two consumers had this logic (the gallery's browse loop and the menu daemon's
 * button adapter), each with its own static callback and its own idea of how to
 * log SAM chatter. One implementation, so a fix to the mapping lands everywhere.
 */

#include "ui/input/appkeys.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#include "hw/sam/sam.h"

struct app_keys {
    sam *sam;
    app_key_fn fn;
    void *user;
    int info_shown;
};

static app_key key_for_bit(uint8_t bit)
{
    switch (bit) {
    case SAM_BTN_UP:
        return APP_KEY_UP;
    case SAM_BTN_DOWN:
        return APP_KEY_DOWN;
    case SAM_BTN_SELECT:
        return APP_KEY_SELECT;
    case SAM_BTN_SHUTDOWN:
        return APP_KEY_SHUTDOWN;
    default:
        return APP_KEY_NONE;
    }
}

static void on_button(sam *s, uint8_t state, void *user)
{
    app_keys *k = user;
    (void)s;
    if (k == NULL || k->fn == NULL) {
        return;
    }
    /* Ascending bit order: a simultaneous UP+SELECT always arrives as UP first,
     * so an app can rely on the order rather than on scheduling. */
    for (int bit = 1; bit <= SAM_BTN_SHUTDOWN; bit <<= 1) {
        const app_key key = key_for_bit((uint8_t)bit);
        if (key != APP_KEY_NONE && (state & bit) != 0) {
            k->fn(k->user, key);
        }
    }
}

static void on_info(sam *s, const char *line, void *user)
{
    app_keys *k = user;
    (void)s;
    if (k == NULL || k->info_shown >= 3) {
        return; /* first few lines prove the port is live; after that it is noise */
    }
    fprintf(stderr, "sam: %s\n", line);
    k->info_shown++;
}

app_keys *app_keys_open(const char *device, uint32_t baud, app_key_fn fn, void *user)
{
    if (device == NULL || fn == NULL) {
        return NULL;
    }
    app_keys *k = calloc(1, sizeof(*k));
    if (k == NULL) {
        return NULL;
    }
    k->fn = fn;
    k->user = user;
    sam_callbacks cb = { .on_button = on_button, .on_info = on_info, .user = k };
    k->sam = sam_open(device, baud, &cb);
    if (k->sam == NULL || sam_start(k->sam) != 0) {
        if (k->sam != NULL) {
            sam_close(k->sam);
        }
        free(k);
        return NULL;
    }
    return k;
}

void app_keys_close(app_keys *keys)
{
    if (keys == NULL) {
        return;
    }
    sam_close(keys->sam);
    free(keys);
}
