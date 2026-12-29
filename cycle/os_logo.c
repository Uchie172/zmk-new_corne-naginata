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

#include "logo.h"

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
            bool ink = logo_pixel(x, y, win);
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
