/* test_gui.c — unit tests for the e-ink app shell. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/gui/gui.h"
#include "eink/eink.h"

#include "test_harness.h"


int main(void)
{
    gui_shell *g = gui_shell_create(240, 416);
    CHECK(g != NULL, "create");
    CHECK(gui_shell_create(0, 0) == NULL, "zero size rejected");

    /* empty menu */
    CHECK(gui_shell_render(g, NULL) == -1, "render null out rejected");
    uint8_t packed[12480];
    CHECK(gui_shell_render(g, packed) == -1, "render empty menu rejected");

    /* menu with items */
    gui_menu_item items[3] = {
        { .label = "Clock", .app_id = "clock" },
        { .label = "Weather", .app_id = "weather" },
        { .label = "AI Chat", .app_id = "ai-chat" },
    };
    CHECK(gui_shell_set_menu(g, items, 3) == 0, "set menu");
    CHECK(gui_shell_selected(g) == 0, "starts at 0");
    CHECK(gui_shell_set_menu(NULL, items, 3) == -1, "null shell rejected");
    CHECK(gui_shell_set_menu(g, NULL, 3) == -1, "null items rejected");

    /* render produces a packed frame */
    memset(packed, 0xFF, sizeof(packed));
    CHECK(gui_shell_render(g, packed) == 0, "render ok");
    /* a real menu has content: not all 0xFF */
    int has_content = 0;
    for (size_t i = 0; i < sizeof(packed); i++) {
        if (packed[i] != 0xFF) { has_content = 1; break; }
    }
    CHECK(has_content, "menu pixels present");

    /* Layout mirrored from gui.c for a 240x416 surface: margin 8, 2x header
     * (14 px) + 6 px, 2 px rule, 6 px, rows start at y=34; pitch =
     * (408-34)/count; box height = pitch - 6; 2 px rounded outline.
     * Selected row = inverted band: black fill, white glyphs + icon. */
    const size_t margin = 8, rows_top = 34, rows_bottom = 408, gap = 6;
    const size_t n = 3;
    const size_t pitch = (rows_bottom - rows_top) / n;
    const size_t box_h = pitch - gap;

    /* selected row (index 0) interior: mostly black, with white glyph pixels */
    size_t band_black = 0, band_white = 0;
    for (size_t row = rows_top + 8; row < rows_top + box_h - 8; row++) {
        for (size_t col = margin + 6; col < 240 - margin - 6; col++) {
            int bit = (packed[row * 30 + col / 8] >> (7 - (col % 8))) & 1;
            if (bit) {
                band_white++;
            } else {
                band_black++;
            }
        }
    }
    CHECK(band_black > band_white * 4, "selected band is mostly black");
    CHECK(band_white > 100, "selected band keeps visible glyphs");

    /* a non-selected row must NOT be inverted: its interior is paper, only
     * the 2 px outline and the label/icon glyphs put ink down */
    size_t plain_black = 0, plain_total = 0;
    const size_t r1 = rows_top + pitch;
    for (size_t row = r1 + 8; row < r1 + box_h - 8; row++) {
        for (size_t col = margin + 6; col < 240 - margin - 6; col++) {
            int bit = (packed[row * 30 + col / 8] >> (7 - (col % 8))) & 1;
            plain_total++;
            if (!bit) {
                plain_black++;
            }
        }
    }
    CHECK(plain_black * 100 < plain_total * 8, "unselected row stays white background");

    /* header has ink (title + link glyph) and the bottom margin is clean */
    size_t header_ink = 0, margin_ink = 0;
    for (size_t row = margin; row < rows_top; row++) {
        for (size_t col = 0; col < 240; col++) {
            if (!((packed[row * 30 + col / 8] >> (7 - (col % 8))) & 1)) {
                header_ink++;
            }
        }
    }
    for (size_t row = 410; row < 416; row++) {
        for (size_t col = 0; col < 240; col++) {
            if (!((packed[row * 30 + col / 8] >> (7 - (col % 8))) & 1)) {
                margin_ink++;
            }
        }
    }
    CHECK(header_ink > 200, "header renders title + glyph");
    CHECK(margin_ink == 0, "bottom margin left clean");

    /* navigation */
    gui_shell_navigate(g, 1);
    CHECK(gui_shell_selected(g) == 1, "down to 1");
    gui_shell_navigate(g, 1);
    CHECK(gui_shell_selected(g) == 2, "down to 2");
    gui_shell_navigate(g, 1);
    CHECK(gui_shell_selected(g) == 0, "wraps to 0");
    gui_shell_navigate(g, -1);
    CHECK(gui_shell_selected(g) == 2, "up wraps to 2");

    /* buttons: edge-triggered */
    CHECK(gui_shell_handle_button(g, 0) == GUI_KEY_NONE, "no button");
    CHECK(gui_shell_handle_button(g, GUI_KEY_DOWN) == GUI_KEY_DOWN, "down press");
    CHECK(gui_shell_selected(g) == 0, "down navigated to 0");
    CHECK(gui_shell_handle_button(g, GUI_KEY_DOWN) == GUI_KEY_NONE,
          "held button not re-triggered");
    CHECK(gui_shell_handle_button(g, GUI_KEY_SELECT) == GUI_KEY_SELECT, "select");
    CHECK(gui_shell_handle_button(g, GUI_KEY_SHUTDOWN) == GUI_KEY_SHUTDOWN, "shutdown");

    /* full pipeline: shell render -> eink frame (visual parity) */
    eink_frame *e = eink_create(240, 416);
    CHECK(e != NULL, "eink create");
    uint8_t frame_out[12480];
    /* build a gray frame from the packed one (unpack: bit=1 -> 255) */
    uint8_t gray[240 * 416];
    for (size_t row = 0; row < 416; row++) {
        for (size_t col = 0; col < 240; col++) {
            size_t byte = row * 30 + col / 8;
            int bit = (packed[byte] >> (7 - (col % 8))) & 1;
            gray[row * 240 + col] = bit ? 255 : 0;
        }
    }
    CHECK(eink_render_gray(e, gray, frame_out) == 12480, "pipeline render");
    eink_free(e);

    gui_shell_free(g);
    CHECK(gui_shell_selected(NULL) == 0, "null selected safe");

    /* The header address: drawing it must change the frame, and leaving it unset
     * must not — an unknown value draws nothing is the header's whole rule, and the
     * oracle hash above only holds if the "unset" case is byte-identical. */
    {
        gui_shell *h = gui_shell_create(240, 416);
        CHECK(h != NULL, "ip: create");
        gui_menu_item row[2] = {
            { .label = "One", .app_id = "one" },
            { .label = "Two", .app_id = "two" },
        };
        CHECK(gui_shell_set_menu(h, row, 2) == 0, "ip: set menu");
        uint8_t without[12480], empty[12480], with[12480];
        CHECK(gui_shell_render(h, without) == 0, "ip: render unset");
        gui_shell_set_ip(h, "");
        CHECK(gui_shell_render(h, empty) == 0, "ip: render empty");
        CHECK(memcmp(without, empty, sizeof(without)) == 0,
              "an empty address draws nothing");
        gui_shell_set_ip(h, "192.168.1.251");
        CHECK(gui_shell_render(h, with) == 0, "ip: render set");
        CHECK(memcmp(without, with, sizeof(without)) != 0,
              "the address reaches the glass");
        gui_shell_set_ip(h, NULL);
        CHECK(gui_shell_render(h, empty) == 0, "ip: render null-cleared");
        CHECK(memcmp(without, empty, sizeof(without)) == 0,
              "clearing with NULL draws nothing again");
        gui_shell_free(h);
    }

    return TEST_END("test_gui");
}
