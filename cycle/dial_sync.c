#include <zephyr/logging/log.h>
#include <zmk/event_manager.h>
#include "dial_state.h"
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zephyr/bluetooth/conn.h>
#include <zmk/split/central.h>
#endif

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

// Separate one-way messages prevent a received event being echoed to its sender.
struct dial_query { uint8_t version; };
ZMK_EVENT_DECLARE(dial_query);
ZMK_EVENT_DECLARE(dial_state);
ZMK_EVENT_IMPL(dial_query);
ZMK_EVENT_IMPL(dial_state);
ZMK_RELAY_EVENT_CENTRAL_TO_PERIPHERAL(dial_state, ds2, );
ZMK_RELAY_EVENT_PERIPHERAL_TO_CENTRAL(dial_query, dq2, );

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
ZMK_RELAY_EVENT_HANDLE(dial_query, dq2, );

static atomic_t force_send;
static void publish(struct k_work *work) {
    static struct dial_state previous = {255, 255, 255};
    struct dial_state now = dial_current();
    if (!atomic_set(&force_send, 0) && now.base == previous.base &&
        now.action == previous.action && now.flags == previous.flags) return;
    previous = now;
    raise_dial_state(now);
}
static K_WORK_DELAYABLE_DEFINE(publish_work, publish);

void dial_sync_changed(void) {
    // Coalesce layer transitions and avoid sending on every encoder step.
    k_work_reschedule(&publish_work, K_MSEC(35));
}

static int requested(const zmk_event_t *eh) {
    if (as_dial_query(eh)->version == 2) {
        atomic_set(&force_send, 1);
        dial_sync_changed();
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(dial_request, requested);
ZMK_SUBSCRIPTION(dial_request, dial_query);
#else
#include <zmk/display.h>
#include <zmk/events/split_peripheral_status_changed.h>
#include <zmk/split/bluetooth/peripheral.h>
#include "util.h"
#include "input_panel.h"
ZMK_RELAY_EVENT_HANDLE(dial_state, ds2, );

static const char *const labels[ACTION_COUNT] = {
    "VOL", "PAGE", "ZOOM", "TRACK", "SPACE", "TILE", "ARROW", "RGB", "MENU"
};
static atomic_t snapshot = ATOMIC_INIT(-1);
static lv_color_t pixels[CANVAS_SIZE * CANVAS_SIZE];
static lv_obj_t *panel;

static void draw(struct k_work *work) {
    int value = atomic_get(&snapshot);
    draw_input(value < 0 ? -1 : value >> 16);
    if (!panel) {
        panel = lv_canvas_create(lv_scr_act());
        lv_canvas_set_buffer(panel, pixels, 68, 68, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(panel, LV_ALIGN_TOP_LEFT, 0, 0);
    }
    lv_draw_rect_dsc_t ink;
    lv_draw_label_dsc_t small, big;
    init_rect_dsc(&ink, LVGL_FOREGROUND);
    init_label_dsc(&small, LVGL_FOREGROUND, &lv_font_unscii_8, LV_TEXT_ALIGN_CENTER);
    init_label_dsc(&big, LVGL_BACKGROUND, &lv_font_montserrat_16, LV_TEXT_ALIGN_CENTER);
    lv_canvas_fill_bg(panel, LVGL_BACKGROUND, LV_OPA_COVER);
    lv_canvas_draw_text(panel, 0, 4, 68, &small, "DIAL");
    lv_canvas_draw_rect(panel, 1, 16, 66, 26, &ink);
    const char *title = value >= 0 ? labels[value & 255] :
        (zmk_split_bt_peripheral_is_connected() ? "SYNC" : "OFF");
    lv_canvas_draw_text(panel, 1, 19, 66, &big, title);
    if (value >= 0) {
        int base = (value >> 8) & 255;
        for (int i = 0; i < MODE_COUNT; i++) {
            lv_canvas_draw_rect(panel, 7 + i * 14, 46, 12, base == i ? 4 : 1, &ink);
        }
        lv_canvas_draw_text(panel, 0, 55, 68, &small,
                            base == (value & 255) ? "BASE" : labels[base]);
    }
    rotate_canvas(panel, pixels);
}
static K_WORK_DEFINE(draw_work, draw);

static void redraw(void) {
    if (zmk_display_is_initialized()) k_work_submit_to_queue(zmk_display_work_q(), &draw_work);
}

// A link event can precede display initialization at boot.
static void initial_draw(struct k_work *work) { redraw(); }
static K_WORK_DELAYABLE_DEFINE(first_frame, initial_draw);
static int dial_display_start(void) {
    k_work_schedule(&first_frame, K_SECONDS(2));
    return 0;
}
SYS_INIT(dial_display_start, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

static void request(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(query_work, request);
static atomic_t attempts;

static void request(struct k_work *work) {
    if (!zmk_split_bt_peripheral_is_connected() || atomic_get(&snapshot) >= 0) return;
    raise_dial_query((struct dial_query){.version = 2});
    // GATT discovery and encryption can finish after the connection event.
    if (atomic_inc(&attempts) < 5) k_work_reschedule(&query_work, K_SECONDS(2));
}

static int connection(const zmk_event_t *eh) {
    atomic_set(&snapshot, -1);
    atomic_set(&attempts, 0);
    if (as_zmk_split_peripheral_status_changed(eh)->connected) {
        k_work_reschedule(&query_work, K_MSEC(750));
    } else {
        k_work_cancel_delayable(&query_work);
    }
    redraw();
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(dial_link, connection);
ZMK_SUBSCRIPTION(dial_link, zmk_split_peripheral_status_changed);

static int received(const zmk_event_t *eh) {
    struct dial_state s = *as_dial_state(eh);
    if (dial_valid(s) && zmk_split_bt_peripheral_is_connected()) {
        atomic_set(&snapshot, (s.flags << 16) | (s.base << 8) | s.action);
        redraw();
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(dial_receive, received);
ZMK_SUBSCRIPTION(dial_receive, dial_state);
#endif
