#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/logging/log.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/events/sensor_event.h>
#include <zmk/rgb_underglow.h>
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zephyr/bluetooth/conn.h>
#include <zmk/split/central.h>
#include <zmk/keymap.h>
#include <zmk/events/layer_state_changed.h>
#else
#include <zmk/split/bluetooth/peripheral.h>
#endif
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

// Avoid triggering the manual RGB overlay on automatic transitions.
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) && IS_ENABLED(CONFIG_NICE_VIEW_WIDGET_STATUS)
int __real_zmk_rgb_underglow_on(void);
int __real_zmk_rgb_underglow_off(void);
#define lights_on __real_zmk_rgb_underglow_on
#define lights_off __real_zmk_rgb_underglow_off
#else
#define lights_on zmk_rgb_underglow_on
#define lights_off zmk_rgb_underglow_off
#endif

#include "rgb_timeout.h"
struct rgb_remaining { uint32_t ms, view_ms; };
ZMK_EVENT_DECLARE(rgb_remaining);
ZMK_EVENT_IMPL(rgb_remaining);
ZMK_RELAY_EVENT_CENTRAL_TO_PERIPHERAL(rgb_remaining, rg3, );

static atomic_t deadline, view_deadline;
#include <zmk/display.h>
#include <lvgl.h>

// nice!view has no DISP enable pin. Cover both the screen and top canvas.
static void view_update(struct k_work *work) {
    static bool blank;
    if (!zmk_display_is_initialized()) return;
    bool expired = (int32_t)((uint32_t)atomic_get(&view_deadline) - k_uptime_get_32()) <= 0;
    if (blank == expired) return;
    blank = expired;
    lv_obj_t *cover = lv_layer_sys();
    if (blank) lv_obj_set_style_bg_color(cover, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(cover, blank ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_invalidate(cover);
}
static K_WORK_DEFINE(view_work, view_update);
static void view_check(struct k_work *work) {
    if (zmk_display_is_initialized()) k_work_submit_to_queue(zmk_display_work_q(), &view_work);
}
static K_WORK_DELAYABLE_DEFINE(view_timer, view_check);
static void extend_view(uint32_t ms) {
    uint32_t now = k_uptime_get_32();
    uint32_t old = atomic_set(&view_deadline, now + ms);
    if ((int32_t)(old - now) <= 0) view_check(NULL);
    k_work_reschedule(&view_timer, K_MSEC(ms));
}
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
static void relay_time(int32_t left) {
    int32_t view = (int32_t)((uint32_t)atomic_get(&view_deadline) - k_uptime_get_32());
    raise_rgb_remaining((struct rgb_remaining){.ms = MAX(left,0), .view_ms = MAX(view,0)});
}
// A link may not yet have existed when the first key was pressed.
static void resend(struct k_work *work) {
    int32_t left = (int32_t)((uint32_t)atomic_get(&deadline) - k_uptime_get_32());
    relay_time(left);
}
static K_WORK_DELAYABLE_DEFINE(resend_work, resend);
void rgb_resync(void) { k_work_reschedule(&resend_work, K_MSEC(200)); }
#endif
static bool auto_off;
static void update(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(light_work, update);

static void extend(uint32_t ms) {
    atomic_set(&deadline, k_uptime_get_32() + ms);
    k_work_reschedule(&light_work, K_NO_WAIT);
}

static void update(struct k_work *work) {
    int32_t left = (int32_t)((uint32_t)atomic_get(&deadline) - k_uptime_get_32());
    bool on;
    if (zmk_rgb_underglow_get_state(&on)) return;
    if (left <= 0) {
        if (on) {
            lights_off();
            auto_off = true;
        }
        return;
    }
    if (auto_off) {
        if (!on) lights_on();
        auto_off = false;
    }
    int delay = left;
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    static int64_t peer_until;
    int64_t now = k_uptime_get();
    struct rgb_plan plan = rgb_next(left, peer_until-now);
    if (plan.send) {
        relay_time(left);
        peer_until = now + left;
    }
    delay = plan.delay;
#endif
    k_work_schedule(&light_work, K_MSEC(delay));
}

static int user_input(const zmk_event_t *eh) {
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    extend_view(VIEW_IDLE_MS);
    extend(rgb_timeout(zmk_keymap_highest_layer_active()));
#else
    if (!zmk_split_bt_peripheral_is_connected()) {
        extend_view(VIEW_IDLE_MS);
        extend(RGB_IDLE_MS);
    }
#endif
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(rgb_user, user_input);
ZMK_SUBSCRIPTION(rgb_user, zmk_position_state_changed);
ZMK_SUBSCRIPTION(rgb_user, zmk_sensor_event);

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
ZMK_SUBSCRIPTION(rgb_user, zmk_layer_state_changed);
#else
ZMK_RELAY_EVENT_HANDLE(rgb_remaining, rg3, );
static int peer_input(const zmk_event_t *eh) {
    const struct rgb_remaining *event = as_rgb_remaining(eh);
    if (event->view_ms <= VIEW_IDLE_MS && event->ms <= VIEW_IDLE_MS) {
        extend_view(event->view_ms);
        extend(event->ms);
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(rgb_peer, peer_input);
ZMK_SUBSCRIPTION(rgb_peer, rgb_remaining);
#endif

// Run after settings_load has restored the saved color, effect and power.
static int rgb_start(void) {
    static bool started;
    if (!started) {
        started = true;
        extend_view(VIEW_IDLE_MS);
        lights_on();
        atomic_set(&deadline, k_uptime_get_32() + RGB_IDLE_MS);
        k_work_reschedule(&light_work, K_MSEC(RGB_IDLE_MS));
    }
    return 0;
}
SETTINGS_STATIC_HANDLER_DEFINE(sadie_rgb, "sadie_rgb", NULL, NULL, rgb_start, NULL);
