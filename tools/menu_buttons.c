/* menu_buttons.c — SAM UART buttons -> one callback per press.
 *
 * Parsing, framing and CRC live in src/hw/sam; this file only maps the module's
 * bitmask callback onto the daemon's key callback, so there is exactly one
 * implementation of the protocol in the tree.
 */

#include "menu_buttons.h"

#include <stddef.h>
#include <stdio.h>

#include "hw/sam/sam.h"

static menu_key_fn g_fn;
static void *g_ud;
static sam *g_sam;

static void on_button(sam *s, uint8_t state, void *user)
{
    (void)s;
    (void)user;
    if (g_fn == NULL) {
        return;
    }
    for (int bit = 1; bit <= SAM_BTN_SHUTDOWN; bit <<= 1) {
        if (state & bit) {
            g_fn(g_ud, bit);
        }
    }
}

static void on_info(sam *s, const char *line, void *user)
{
    (void)s;
    (void)user;
    /* First few lines prove the port is live and framing matches; after that
     * SAM chatter is noise and is dropped. */
    static int shown;
    if (shown < 3) {
        fprintf(stderr, "sam: %s\n", line);
        shown++;
    }
}

int menu_buttons_start(const char *dev, uint32_t baud, menu_key_fn fn, void *ud)
{
    if (dev == NULL || fn == NULL) {
        return -1;
    }
    g_fn = fn;
    g_ud = ud;
    sam_callbacks cb = {.on_button = on_button, .on_info = on_info, .user = NULL};
    g_sam = sam_open(dev, baud, &cb);
    if (g_sam == NULL) {
        return -1;
    }
    if (sam_start(g_sam) != 0) {
        sam_close(g_sam);
        g_sam = NULL;
        return -1;
    }
    return 0;
}

void menu_buttons_stop(void)
{
    if (g_sam != NULL) {
        sam_close(g_sam);
        g_sam = NULL;
    }
    g_fn = NULL;
    g_ud = NULL;
}
