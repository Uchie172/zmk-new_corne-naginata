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
struct rgb_remaining { uint32_t ms; };
ZMK_EVENT_DECLARE(rgb_remaining);
ZMK_EVENT_IMPL(rgb_remaining);
ZMK_RELAY_EVENT_CENTRAL_TO_PERIPHERAL(rgb_remaining, rg2, );

static atomic_t deadline;
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
// A link may not yet have existed when the first key was pressed.
static void resend(struct k_work *work) {
    int32_t left = (int32_t)((uint32_t)atomic_get(&deadline) - k_uptime_get_32());
    if (left > 0 && left <= RGB_IDLE_MS)
        raise_rgb_remaining((struct rgb_remaining){.ms = left});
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
        raise_rgb_remaining((struct rgb_remaining){.ms = left});
        peer_until = now + left;
    }
    delay = plan.delay;
#endif
    k_work_schedule(&light_work, K_MSEC(delay));
}

static int user_input(const zmk_event_t *eh) {
    extend(RGB_IDLE_MS);
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(rgb_user, user_input);
ZMK_SUBSCRIPTION(rgb_user, zmk_position_state_changed);
ZMK_SUBSCRIPTION(rgb_user, zmk_sensor_event);

#if !IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
ZMK_RELAY_EVENT_HANDLE(rgb_remaining, rg2, );
static int peer_input(const zmk_event_t *eh) {
    uint32_t ms = as_rgb_remaining(eh)->ms;
    if (ms && ms <= RGB_IDLE_MS) extend(ms);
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
        lights_on();
        atomic_set(&deadline, k_uptime_get_32() + RGB_IDLE_MS);
        k_work_reschedule(&light_work, K_MSEC(RGB_IDLE_MS));
    }
    return 0;
}
SETTINGS_STATIC_HANDLER_DEFINE(sadie_rgb, "sadie_rgb", NULL, NULL, rgb_start, NULL);
