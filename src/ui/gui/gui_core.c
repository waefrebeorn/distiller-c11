/* gui_core.c — shell lifecycle, menu ownership, navigation, buttons. */

#include "gui_internal.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

gui_shell *gui_shell_create(size_t width, size_t height)
{
    if (width == 0 || height == 0) {
        return NULL;
    }
    gui_shell *g = calloc(1, sizeof(*g));
    if (g == NULL) {
        return NULL;
    }
    g->width = width;
    g->height = height;
    g->battery_pct = -1;
    g->wifi_ok = -1;
    /* One pipeline per shell: the dither and pack scratch is reused by every
     * render instead of being allocated and freed on each frame. */
    g->pipe = eink_create(width, height);
    if (g->pipe == NULL) {
        free(g);
        return NULL;
    }
    eink_set_dither_mode(g->pipe, EINK_DITHER_BAYER8);
    return g;
}

void gui_shell_set_status(gui_shell *g, int battery_pct, int wifi_ok)
{
    if (g == NULL) {
        return;
    }
    g->battery_pct = battery_pct;
    g->wifi_ok = wifi_ok;
}

void gui_shell_set_ip(gui_shell *g, const char *ip)
{
    if (g == NULL) {
        return;
    }
    snprintf(g->ip, sizeof(g->ip), "%s", (ip != NULL) ? ip : "");
}

void gui_shell_free(gui_shell *g)
{
    if (g == NULL) {
        return;
    }
    free(g->items);
    eink_free(g->pipe);
    free(g);
}

int gui_shell_set_menu(gui_shell *g, const gui_menu_item *items, size_t count)
{
    if (g == NULL || (items == NULL && count > 0)) {
        return -1;
    }
    gui_menu_item *ni = NULL;
    if (count > 0) {
        ni = malloc(count * sizeof(gui_menu_item));
        if (ni == NULL) {
            return -1;
        }
        memcpy(ni, items, count * sizeof(gui_menu_item));
    }
    free(g->items);
    g->items = ni;
    g->count = count;
    if (g->selected >= count) {
        g->selected = 0;
    }
    return 0;
}

void gui_shell_navigate(gui_shell *g, int dir)
{
    if (g == NULL || g->count == 0) {
        return;
    }
    if (dir < 0) {
        g->selected = (g->selected == 0) ? g->count - 1 : g->selected - 1;
    } else {
        g->selected = (g->selected + 1) % g->count;
    }
}

size_t gui_shell_selected(const gui_shell *g)
{
    return g ? g->selected : 0;
}

gui_key gui_shell_handle_button(gui_shell *g, uint8_t state)
{
    if (g == NULL) {
        return GUI_KEY_NONE;
    }
    uint8_t pressed = (uint8_t)(state & ~g->last_button & 0x0F);
    g->last_button = (uint8_t)(state & 0x0F);
    if (pressed & GUI_KEY_UP) {
        gui_shell_navigate(g, -1);
        return GUI_KEY_UP;
    }
    if (pressed & GUI_KEY_DOWN) {
        gui_shell_navigate(g, 1);
        return GUI_KEY_DOWN;
    }
    if (pressed & GUI_KEY_SELECT) {
        return GUI_KEY_SELECT;
    }
    if (pressed & GUI_KEY_SHUTDOWN) {
        return GUI_KEY_SHUTDOWN;
    }
    return GUI_KEY_NONE;
}
