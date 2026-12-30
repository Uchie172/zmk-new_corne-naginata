// The upper 20 rows belong to nice!view's battery and transport indicators.
#define DT_DRV_COMPAT uchie_dial
#include <zephyr/init.h>
#include <zmk/display.h>
#include <zmk/keymap.h>
#include <zmk/events/layer_state_changed.h>
#include "util.h"

enum { WIDTH = 68, HEIGHT = 48 };
static lv_color_t pixels[WIDTH * HEIGHT];
static lv_obj_t *canvas;
static bool compact;
void logo_layout(bool small) {
    compact=small;
    if (canvas) {
        lv_obj_align(canvas,LV_ALIGN_TOP_LEFT,small ? 92 : 72,0);
        lv_obj_move_foreground(canvas);
    }
}

#include "logo.h"
#include "boot_orbit.h"
#include <zmk/events/hid_indicators_changed.h>
#include "dial_state.h"
static void draw_logo(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(logo_work, draw_logo);
#include <zmk/events/sensor_event.h>
static atomic_t turn_stamp;
static int on_turn(const zmk_event_t *eh) {
    const struct zmk_sensor_event *ev = as_zmk_sensor_event(eh);
    if (ev->channel_data_size && zmk_display_is_initialized()) {
        struct sensor_value v = ev->channel_data[0].value;
        int delta = v.val1 ? v.val1 : v.val2;
        if (delta) {
            atomic_set(&turn_stamp, (k_uptime_get_32() & ~1U) | (delta < 0));
            k_work_schedule_for_queue(zmk_display_work_q(), &logo_work, K_NO_WAIT);
        }
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(logo_turn, on_turn);
ZMK_SUBSCRIPTION(logo_turn, zmk_sensor_event);

static void draw_logo(struct k_work *work) {
    if (!zmk_display_is_initialized()) return;
    bool win = zmk_keymap_layer_active(DT_INST_PROP(0, windows_layer)) ||
               zmk_keymap_layer_active(DT_INST_PROP(0, windows_nag_layer));
    static bool last;
    static int previous_frame = -1;
    int frame = boot_frame(true);
    atomic_val_t turn = atomic_get(&turn_stamp);
    uint32_t elapsed = (k_uptime_get_32() - ((uint32_t)turn & ~1U));
    static uint32_t burst_start;
    static atomic_val_t last_turn;
    if (turn && elapsed < 400) {
        uint32_t stamp = (uint32_t)turn & ~1U;
        if (!last_turn || ((turn ^ last_turn) & 1) ||
            stamp - ((uint32_t)last_turn & ~1U) >= 400)
            burst_start = stamp;
        last_turn = turn;
        unsigned tick = ((stamp - burst_start + elapsed)/40) % 12;
        frame = ORBIT_END + 1 + tick + (turn & 1)*12;
        k_work_reschedule_for_queue(zmk_display_work_q(), &logo_work, K_MSEC(40));
    }
    if (canvas && frame == previous_frame && last == win) return;
    if (!canvas) {
        canvas = lv_canvas_create(lv_scr_act());
        if (!canvas) return;
        lv_canvas_set_buffer(canvas, pixels, HEIGHT, WIDTH, LV_IMG_CF_TRUE_COLOR);
        logo_layout(compact);
    }
    previous_frame = frame;
    last = win;
    // Write directly in the panel's clockwise orientation.
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            bool ink = logo_pixel(x, y - 1, win);
            if (frame < 0) ink = sadie_pixel(x, y-1, frame + SADIE_FRAMES);
            else if (frame > ORBIT_END) {
                int tick = frame - ORBIT_END - 1;
                ink |= orbit_pixel(x, y-1, (tick%12)*2 + 1, tick >= 12);
            } else ink |= orbit_pixel(x, y-1, frame, false);
            pixels[x * HEIGHT + HEIGHT - 1 - y] = ink ? (LVGL_FOREGROUND) : (LVGL_BACKGROUND);
        }
    }
    lv_obj_invalidate(canvas);
}

static void orbit_tick(struct k_work *work) { draw_logo(work); }

static int on_layer(const zmk_event_t *eh) {
    if (eh && as_zmk_hid_indicators_changed(eh)) dial_sync_changed();
    if (zmk_display_is_initialized())
        k_work_reschedule_for_queue(zmk_display_work_q(), &logo_work, K_MSEC(40));
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(os_logo, on_layer);
ZMK_SUBSCRIPTION(os_logo, zmk_layer_state_changed);
ZMK_SUBSCRIPTION(os_logo, zmk_hid_indicators_changed);

static void start(struct k_work *work) { on_layer(NULL); }
static K_WORK_DELAYABLE_DEFINE(start_work, start);
static int init_logo(void) {
    k_work_schedule(&start_work, K_SECONDS(2));
    return 0;
}
SYS_INIT(init_logo, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
