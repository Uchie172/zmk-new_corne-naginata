// The upper 20 rows belong to nice!view's battery and transport indicators.
#define DT_DRV_COMPAT uchie_dial
#include <zephyr/init.h>
#include <zmk/display.h>
#include <zmk/keymap.h>
#include <zmk/events/layer_state_changed.h>
#include "util.h"

enum { WIDTH = 68, HEIGHT = 46 };
static lv_color_t pixels[WIDTH * HEIGHT];
static lv_obj_t *canvas;

// One run of ink per row, inclusive. The first six rows form the leaf.
static const uint8_t apple[][2] = {
    {19,21},{17,21},{16,20},{15,19},{15,18},{14,16},
    {6,10},{4,12},{3,26},{2,27},{1,26},{1,25},
    {0,24},{0,23},{0,23},{0,23},{0,23},{0,23},
    {0,24},{0,24},{1,25},{1,27},{1,28},{2,28},
    {2,27},{3,27},{3,26},{4,26},{5,25},{5,24},
    {6,23},{7,11}
};

static bool apple_at(int x, int y) {
    if (y == 6 || y == 7 || y == 31)
        return (x >= apple[y][0] && x <= apple[y][1]) ||
               (x >= (y == 7 ? 16 : 18) && x <= (y == 7 ? 25 : 23));
    if (y == 29 && x >= 14 && x <= 15) return false;
    if (y == 30 && x >= 12 && x <= 17) return false;
    return x >= apple[y][0] && x <= apple[y][1];
}

static void draw_logo(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(logo_work, draw_logo);

static void draw_logo(struct k_work *work) {
    if (!zmk_display_is_initialized()) return;
    bool win = zmk_keymap_layer_active(DT_INST_PROP(0, windows_layer)) ||
               zmk_keymap_layer_active(DT_INST_PROP(0, windows_nag_layer));
    static bool last;
    if (canvas && last == win) return;
    if (!canvas) {
        canvas = lv_canvas_create(lv_scr_act());
        if (!canvas) return;
        lv_canvas_set_buffer(canvas, pixels, HEIGHT, WIDTH, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(canvas, LV_ALIGN_TOP_LEFT, 92, 0);
    }
    last = win;
    // Write directly in the panel's clockwise orientation.
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            int u = x - (win ? 19 : 20), v = y - (win ? 8 : 7);
            bool ink = win ? (u >= 0 && u < 30 && v >= 0 && v < 30 &&
                              (u < 14 || u >= 16) && (v < 14 || v >= 16))
                           : (v >= 0 && v < ARRAY_SIZE(apple) && apple_at(u, v));
            pixels[x * HEIGHT + HEIGHT - 1 - y] = ink ? (LVGL_FOREGROUND) : (LVGL_BACKGROUND);
        }
    }
    lv_obj_invalidate(canvas);
}

static int on_layer(const zmk_event_t *eh) {
    if (zmk_display_is_initialized())
        k_work_reschedule_for_queue(zmk_display_work_q(), &logo_work, K_MSEC(40));
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(os_logo, on_layer);
ZMK_SUBSCRIPTION(os_logo, zmk_layer_state_changed);

static void start(struct k_work *work) { on_layer(NULL); }
static K_WORK_DELAYABLE_DEFINE(start_work, start);
static int init_logo(void) {
    k_work_schedule(&start_work, K_SECONDS(2));
    return 0;
}
SYS_INIT(init_logo, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
