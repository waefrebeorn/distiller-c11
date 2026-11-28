/* gui_row.c — one menu row: rounded band, label, icon.
 *
 * Split from gui_render.c because a row is the unit that gets re-drawn on every
 * selection change, and because the label/icon fitting is the part that has to
 * be reasoned about on its own ("the icon disappeared" was always the label
 * winning the width, not the icon failing to draw).
 */

#include "gui_internal.h"

#include <string.h>

#include "icons.h"

/* Label to icon, by substring so real registry names work: the apps are called
 * WIFI_SETTING, CAMERA_PRINT, TRANSCRIPTION, not "wifi" and "camera". */
static const uint8_t *icon_for(const char *label)
{
    static const struct {
        const char *needle;
        const uint8_t *bits;
    } table[] = {
        {"WIFI", gui_icon_wifi},       {"NET", gui_icon_wifi},
        {"WLAN", gui_icon_wifi},       {"CAMERA", gui_icon_camera},
        {"PHOTO", gui_icon_camera},    {"AUDIO", gui_icon_audio},
        {"SPEECH", gui_icon_audio},    {"VOICE", gui_icon_audio},
        {"DISPLAY", gui_icon_gallery}, {"GALLERY", gui_icon_gallery},
        {"IMAGE", gui_icon_gallery},   {"TEXT", gui_icon_text},
        {"NOTE", gui_icon_text},
    };
    for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); ++i) {
        if (strstr(label, table[i].needle) != NULL) {
            return table[i].bits;
        }
    }
    return gui_icon_text;
}

void gui_draw_row(canvas *c, const gui_layout *l, const gui_menu_item *item,
                  size_t box_y, int inverted)
{
    const size_t cw = canvas_width(c);
    const size_t box_x = l->margin;
    const size_t box_w = (cw > 2 * l->margin) ? cw - 2 * l->margin : cw;

    canvas_set_pen(c, 0);
    if (inverted) {
        canvas_fill_round_rect(c, box_x, box_y, box_w, l->box_h, l->box_r);
    } else {
        canvas_round_rect(c, box_x, box_y, box_w, l->box_h, l->box_r, l->box_t);
    }
    canvas_set_pen(c, inverted ? 255 : 0);

    /* label: shrink to scale 1 rather than run into the icon column */
    const size_t max_w = (l->icon_x > l->label_x + 6) ? l->icon_x - 6 - l->label_x
                                                      : box_w;
    unsigned scale = canvas_fit_scale(item->label, max_w, (unsigned)l->label_scale);
    if (scale == 0) {
        scale = 1;
    }
    const size_t th = canvas_text_height(scale);
    const size_t ty = box_y + ((l->box_h > th) ? (l->box_h - th) / 2 : 0);
    canvas_draw_text_bold(c, item->label, l->label_x, ty, scale);

    /* icon, vertically centred in the band */
    const size_t iy = box_y + ((l->box_h > GUI_ICON_H) ? (l->box_h - GUI_ICON_H) / 2 : 0);
    canvas_draw_icon(c, icon_for(item->label), l->icon_x, iy, GUI_ICON_W, GUI_ICON_H);

    canvas_set_pen(c, 0);
}
