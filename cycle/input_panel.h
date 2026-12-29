#pragma once
#include "logo.h"
#include "boot_orbit.h"
#include "layer_badge.h"

#include "lock_badges.h"

static void draw_mac_status(lv_obj_t *canvas, struct mac_status mac) {
    char name[APP_LEN+1] = {0};
    memcpy(name, mac.app, APP_LEN);
    lv_draw_label_dsc_t label;
    init_label_dsc(&label, LVGL_FOREGROUND, &lv_font_montserrat_12, LV_TEXT_ALIGN_CENTER);
    if (lv_txt_get_width(name, strlen(name), label.font, 0, LV_TEXT_FLAG_NONE) > 66)
        label.font = &lv_font_unscii_8;
    lv_canvas_draw_text(canvas, 0, 16-label.font->line_height/2, 68, &label, name);
}

static int slide_offset;
// The lower canvas is scratch space until the grid or layer label is painted.
static void draw_layer_title(lv_obj_t *canvas, int y, int layer) {
    bool active = layer >= 0 && layer_inverted(layer);
    if (active) {
        lv_draw_rect_dsc_t ink;
        init_rect_dsc(&ink, LVGL_FOREGROUND);
        lv_canvas_draw_rect(canvas, 0, y, 68, 20, &ink);
    }
    lv_draw_label_dsc_t text;
    init_label_dsc(&text, active ? (LVGL_BACKGROUND) : (LVGL_FOREGROUND),
                   &lv_font_montserrat_14, LV_TEXT_ALIGN_CENTER);
    const char *title = layer >= 0 ? layer_badge(layer) :
        (zmk_split_bt_peripheral_is_connected() ? "SYNC" : "OFF");
    draw_bold_label(canvas, 0, y + (20 - lv_font_montserrat_14.line_height)/2, 68, &text, title);
    if (slide_offset) {
        lv_color_t *data = (lv_color_t *)lv_canvas_get_img(canvas)->data;
        for (int row = y; row < y+20; row++) {
            lv_color_t *line = data + row*68;
            for (int x = 67; x >= 0; x--)
                line[x] = x >= slide_offset ? line[x-slide_offset] : (LVGL_BACKGROUND);
        }
    }
}

static void draw_input(lv_obj_t *canvas, lv_color_t *scratch, int flags, int layer, bool grid, unsigned ime) {
    static lv_color_t buf[68 * 72];
    static lv_obj_t *input;
    if (!input) {
        input = lv_canvas_create(lv_scr_act());
        if (!input) return;
        lv_canvas_set_buffer(input, buf, 72, 68, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(input, LV_ALIGN_TOP_LEFT, 68, 0);
    }
    bool enabled = flags >= 0 && (flags & INPUT_NAG);
    lv_canvas_fill_bg(canvas, LVGL_BACKGROUND, LV_OPA_COVER);
    bool paired = flags >= 0 && !(flags & INPUT_WIN) && ime;
    lv_img_dsc_t *img = lv_canvas_get_img(canvas);
    if (enabled) {
        // Swept blade, collar and long shaft, centered with the IME glyph.
        static const char shape[][37] = {
            "                                   #",
            "                                ### ",
            "                            ####### ",
            "                        ##########  ",
            "                     ###########    ",
            "                  ###########       ",
            "                # ########          ",
            "                ## ###              ",
            "              ## ##                 ",
            "            ####  #                 ",
            "          ####                      ",
            "        ####                        ",
            "      ####                          ",
            "    ####                            ",
            "  ####                              ",
            "####                                ",
            "##                                  ",
        };
        for (int y = 0; y < ARRAY_SIZE(shape); ++y)
            for (int x = 0; x < 36; ++x)
                if (shape[y][x] == '#')
                    lv_img_buf_set_px_color(img, (paired ? 6 : 16)+x, 1+y, LVGL_FOREGROUND);
    }
    if (paired) {
        for (int row=2; row<15; row++)
            for (int col=2; col<15; col++)
                if (ime_pixel(ime,col,row))
                    lv_img_buf_set_px_color(img, (enabled ? 47 : 26)+col, 1+row, LVGL_FOREGROUND);
    }
    if (grid) draw_layer_title(canvas, 22, layer);
    int frame = boot_frame(flags >= 0 && !grid);
    int start = grid ? 30 : 46;
    for (int y = 0; y < 72; y++) {
        for (int x = 0; x < 68; x++) {
            int u = grid ? (x - 34)*4/3 + 34 : x;
            int v = grid ? y*4/3 + 4 : y;
            bool ink = flags >= 0 && y < start && logo_pixel(u, v, flags & INPUT_WIN);
            if (frame < 0) ink = sadie_pixel(x, y, frame + SADIE_FRAMES);
            else if (frame < ORBIT_END) ink |= orbit_pixel(x, y, frame, true);
            buf[x*72 + 71-y] = y >= start ? scratch[(y-start)*68 + x] :
                                  ink ? (LVGL_FOREGROUND) : (LVGL_BACKGROUND);
        }
    }
    lv_obj_invalidate(input);
}
