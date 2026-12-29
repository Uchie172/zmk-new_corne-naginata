#include "util.h"

// 5x7 glyphs, doubled for the monochrome display. Keep x >= 48 for transport.
static const uint8_t digits[11][7] = {
    {14,17,17,17,17,17,14}, {4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31},     {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2},     {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14},
    {24,25,2,4,8,19,3}, // %
};

static void glyph(lv_img_dsc_t *img, int x, unsigned index) {
    for (int y = 0; y < 14; ++y) {
        for (int col = 0; col < 10; ++col) {
            if (digits[index][y / 2] & (16 >> (col / 2))) {
                lv_img_buf_set_px_color(img, x + col, y + 2, LVGL_FOREGROUND);
            }
        }
    }
}

void __wrap_draw_battery(lv_obj_t *canvas, const struct status_state *state) {
    lv_img_dsc_t *img = lv_canvas_get_img(canvas);
    unsigned pct = MIN(state->battery, 100);
    int x = 0;
    if (pct == 100) {
        glyph(img, 0, 1);
        x = 9;
    }
    if (pct >= 10) {
        glyph(img, x, (pct / 10) % 10);
        x += 11;
    }
    glyph(img, x, pct % 10);
    glyph(img, x + 12, 10);
    if (state->charging) {
        // USB power indicator, independent of the measured charge percentage.
        static const uint8_t bolt[] = {1,3,6,6,12,12,31,6,6,12,12,8,16};
        for (int y = 0; y < ARRAY_SIZE(bolt); ++y) {
            for (int col = 0; col < 5; ++col) {
                if (bolt[y] & (16 >> col)) {
                    lv_img_buf_set_px_color(img, 43 + col, y + 2, LVGL_FOREGROUND);
                }
            }
        }
    }
}
