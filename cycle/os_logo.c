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

#include "logo.h"
#include "boot_orbit.h"
#include <zmk/hid.h>
#include <zmk/hid_indicators.h>
#include <zmk/events/hid_indicators_changed.h>
#include "lock_badges.h"
#include <zmk/events/keycode_state_changed.h>

// HID bit order: Control, Shift, Option/Alt, Command/Windows.
static bool mod_pixel(int x, int y, bool win, unsigned mods) {
    static const uint16_t mac[][13] = {
        {0,0,0,64,224,496,952,1820,3598,1548,0,0,0},
        {64,224,496,952,1820,3598,7967,7967,792,792,792,1016,1016},
        {0,0,7839,7839,768,384,192,96,48,24,31,31,0},
        {3598,6939,4370,8191,3854,272,272,272,3854,8191,4370,6939,3598},
    };
    static const uint8_t windows[][7] = {
        {14,17,16,16,16,17,14}, {15,16,16,14,1,1,30},
        {14,17,17,31,17,17,17}, {17,17,17,21,21,21,10},
    };
    int slot = x / 17, col = x % 17 - 2;
    if (!(mods & BIT(slot)) || col < 0 || col >= 13) return false;
    if (win) return col >= 1 && col < 11 && (windows[slot][y/2] & (16 >> ((col-1)/2)));
    return mac[slot][y] & (4096 >> col);
}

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
    unsigned raw = zmk_hid_get_explicit_mods();
    unsigned mods = (raw | (raw >> 4)) & 15;
    unsigned leds = zmk_hid_indicators_get_current_profile() & 2;
    static unsigned last_mods, last_leds;
    static bool last;
    static int previous_frame = -1;
    int frame = boot_frame(true);
    atomic_val_t turn = atomic_get(&turn_stamp);
    uint32_t elapsed = (k_uptime_get_32() - ((uint32_t)turn & ~1U));
    static uint32_t burst_start;
    static atomic_val_t last_turn;
    if (turn && elapsed < 400 && !mods && !leds) {
        uint32_t stamp = (uint32_t)turn & ~1U;
        if (!last_turn || ((turn ^ last_turn) & 1) ||
            stamp - ((uint32_t)last_turn & ~1U) >= 400)
            burst_start = stamp;
        last_turn = turn;
        unsigned tick = ((stamp - burst_start + elapsed)/40) % 12;
        frame = ORBIT_END + 1 + tick + (turn & 1)*12;
        k_work_reschedule_for_queue(zmk_display_work_q(), &logo_work, K_MSEC(40));
    }
    if (canvas && frame == previous_frame && last == win && last_mods == mods && last_leds == leds) return;
    if (!canvas) {
        canvas = lv_canvas_create(lv_scr_act());
        if (!canvas) return;
        lv_canvas_set_buffer(canvas, pixels, HEIGHT, WIDTH, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(canvas, LV_ALIGN_TOP_LEFT, 92, 0);
    }
    previous_frame = frame;
    last = win;
    last_mods = mods;
    last_leds = leds;
    // Write directly in the panel's clockwise orientation.
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            bool ink = !mods ? logo_pixel(x, y - 2, win)
                       : y >= 35 ? mod_pixel(x, y - 35, win, mods)
                                 : logo_pixel(x, y + 6, win);
            if (!mods && !leds) {
                if (frame < 0) ink = sadie_pixel(x, y-2, frame + SADIE_FRAMES);
                else if (frame > ORBIT_END) {
                    int tick = frame - ORBIT_END - 1;
                    ink |= orbit_pixel(x, y-2, (tick%12)*2 + 1, tick >= 12);
                } else ink |= orbit_pixel(x, y-2, frame, false);
            }
            ink |= lock_pixel(leds, x, y);

            pixels[x * HEIGHT + HEIGHT - 1 - y] = ink ? (LVGL_FOREGROUND) : (LVGL_BACKGROUND);
        }
    }
    lv_obj_invalidate(canvas);
}

static void orbit_tick(struct k_work *work) { draw_logo(work); }

static int on_layer(const zmk_event_t *eh) {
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

static int on_mod(const zmk_event_t *eh) {
    const struct zmk_keycode_state_changed *ev = as_zmk_keycode_state_changed(eh);
    if (is_mod(ev->usage_page, ev->keycode) && zmk_display_is_initialized())
        k_work_reschedule_for_queue(zmk_display_work_q(), &logo_work, K_MSEC(12));
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(logo_mods, on_mod);
ZMK_SUBSCRIPTION(logo_mods, zmk_keycode_state_changed);
