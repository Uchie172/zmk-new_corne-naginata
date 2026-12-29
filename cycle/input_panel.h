#pragma once
#include "logo.h"

// 4x7 glyphs rendered at 2x. NAG and the state have separate spacing.
static const uint8_t letters[][7] = {
    {9,9,13,15,11,9,9}, // N
    {6,9,9,15,9,9,9},   // A
    {7,8,8,11,9,9,7},   // G
    {6,9,9,9,9,9,6},    // O
    {15,8,8,14,8,8,8},  // F
    {0,0,0,15,0,0,0},   // -
};

static bool input_text(int x, int y, int flags) {
    const uint8_t on[] = {0,1,2,3,0};
    const uint8_t off[] = {0,1,2,3,4,4};
    const uint8_t unknown[] = {0,1,2,5,5};
    bool enabled = flags >= 0 && (flags & INPUT_NAG);
    const uint8_t *text = flags < 0 ? unknown : enabled ? on : off;
    int count = flags < 0 || enabled ? 5 : 6;
    int pos = x - (count == 6 ? 3 : 8);
    if (pos >= 30 && pos < 34) return false;
    if (pos >= 34) pos -= 4;
    if (pos < 0 || pos >= count * 10 || pos % 10 >= 8) return false;
    return letters[text[pos / 10]][y / 2] & (8 >> ((pos % 10) / 2));
}

// Cover exactly the 72 rows between the battery and the DIAL widget.
static void draw_input(int flags) {
    static lv_color_t buf[68 * 72];
    static lv_obj_t *input;
    static int last = -2;
    if (last == flags) return;
    if (!input) {
        input = lv_canvas_create(lv_scr_act());
        if (!input) return;
        lv_canvas_set_buffer(input, buf, 72, 68, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(input, LV_ALIGN_TOP_LEFT, 68, 0);
    }
    last = flags;
    for (int y = 0; y < 72; y++) {
        for (int x = 0; x < 68; x++) {
            bool ink = flags >= 0 && logo_pixel(x, y, flags & INPUT_WIN);
            if (y >= 46 && y < 68) {
                bool text = y >= 50 && y < 64 && input_text(x, y - 50, flags);
                ink = flags >= 0 && (flags & INPUT_NAG) ? !text : text;
            }
            buf[x * 72 + 71 - y] = ink ? (LVGL_FOREGROUND) : (LVGL_BACKGROUND);
        }
    }
    lv_obj_invalidate(input);
}
