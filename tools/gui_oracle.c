/* gui_oracle.c — hash the packed frame for a fixed menu.
 *
 * The split/refactor proof for the gui: the same eight items, the same status,
 * the same selection, hashed. Any change to layout, glyphs, dither or packing
 * moves the hash, so a refactor that "should not change anything" can be checked
 * instead of believed.
 *
 * Reference: items=8 selected=3 bytes=12480 black=21.5% hash=28a29e595d94438a
 * Verified identical before and after the render moved onto the src/eink
 * pipeline (HEAD build vs working tree, same program, same inputs).
 *
 * usage: gui_oracle [label...]
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ui/gui/gui.h"

static uint64_t fnv1a(const uint8_t *p, size_t n)
{
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < n; ++i) {
        h ^= p[i];
        h *= 0x100000001b3ull;
    }
    return h;
}

int main(int argc, char **argv)
{
    static const char *defaults[] = {
        "WIFI_SETTING", "TINY_DIFFUSION", "EBOOK_HID",  "GALLERY",
        "CAMERA",       "SOUL",           "SETTINGS",   "ABOUT",
    };
    const char **labels = defaults;
    size_t count = sizeof(defaults) / sizeof(defaults[0]);
    int from_argv = argc > 1;
    if (from_argv) {
        labels = (const char **)(argv + 1);
        count = (size_t)(argc - 1);
    }

    gui_menu_item items[16];
    memset(items, 0, sizeof(items));
    if (count > 16) {
        count = 16;
    }
    for (size_t i = 0; i < count; ++i) {
        snprintf(items[i].label, sizeof(items[i].label), "%s", labels[i]);
        snprintf(items[i].app_id, sizeof(items[i].app_id), "app%zu", i);
    }

    gui_shell *g = gui_shell_create(240, 416);
    if (g == NULL) {
        printf("create failed\n");
        return 1;
    }
    gui_shell_set_status(g, 42, 1);
    gui_shell_set_menu(g, items, count);
    for (int i = 0; i < 3; ++i) {
        gui_shell_navigate(g, 1);
    }

    uint8_t packed[12480];
    if (gui_shell_render(g, packed) != 0) {
        gui_shell_free(g);
        printf("render failed\n");
        return 1;
    }
    gui_shell_free(g);

    size_t ones = 0;
    for (size_t i = 0; i < sizeof(packed); ++i) {
        ones += (size_t)__builtin_popcount(packed[i]);
    }
    printf("items=%zu selected=3 bytes=%zu black=%.1f%% hash=%016llx\n", count,
           sizeof(packed), 100.0 * (1.0 - (double)ones / (240.0 * 416.0)),
           (unsigned long long)fnv1a(packed, sizeof(packed)));
    return 0;
}
