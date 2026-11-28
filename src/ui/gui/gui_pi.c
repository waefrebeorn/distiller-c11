/* gui_pi.c — the menu renderer's C ABI (what a host app or ctypes binds).
 *
 * Nothing here is Python-specific: it is the one-call form of
 * gui_shell_create -> set_menu -> render, so a caller that already owns a
 * panel session can ask for a packed frame without knowing the shell API.
 *
 * Labels arrive '\n'-separated instead of a char** so the ABI has no pointer
 * arrays to marshal (ctypes and FFI both handle one string trivially):
 *
 *   labels = "WIFI_SETTING\nTINY_DIFFUSION\nEBOOK_HID\n"
 *   count  = 3, selected = 1
 *   out    = 12480 bytes (240x416, MSB-first, 1 = white)
 *
 * Returns 0 on success, -1 on bad arguments / render failure.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hw/einkdrv/einkdrv.h" /* EPD_WIDTH/HEIGHT/FRAME_BYTES: one source of panel geometry */
#include "gui.h"

#define GUI_PI_MAX_ITEMS 16
#define GUI_PI_LABEL_MAX 48

unsigned gui_pi_frame_bytes(void)
{
    return (unsigned)EPD_FRAME_BYTES;
}

int gui_pi_menu_frame(const char *labels, unsigned count, unsigned selected,
                      uint8_t *packed_out)
{
    if (labels == NULL || packed_out == NULL || count == 0 ||
        count > GUI_PI_MAX_ITEMS || selected >= count) {
        return -1;
    }
    gui_menu_item items[GUI_PI_MAX_ITEMS];
    memset(items, 0, sizeof(items));

    const char *p = labels;
    unsigned n = 0;
    while (n < count && *p != '\0') {
        const char *nl = strchr(p, '\n');
        size_t len = (nl != NULL) ? (size_t)(nl - p) : strlen(p);
        if (len >= GUI_PI_LABEL_MAX) {
            len = GUI_PI_LABEL_MAX - 1;
        }
        memcpy(items[n].label, p, len);
        items[n].label[len] = '\0';
        snprintf(items[n].app_id, sizeof(items[n].app_id), "app%u", n);
        n++;
        p += (nl != NULL) ? (size_t)(nl - p) + 1 : len;
        if (nl == NULL) {
            break;
        }
    }
    if (n < count) {
        return -1; /* fewer labels than advertised */
    }

    gui_shell *g = gui_shell_create(EPD_WIDTH, EPD_HEIGHT);
    if (g == NULL) {
        return -1;
    }
    if (gui_shell_set_menu(g, items, count) != 0) {
        gui_shell_free(g);
        return -1;
    }
    for (unsigned i = 0; i < selected; i++) {
        gui_shell_navigate(g, 1);
    }
    int rc = gui_shell_render(g, packed_out);
    gui_shell_free(g);
    return rc;
}
