#include <zephyr/logging/log.h>
#include <zmk/event_manager.h>
#include "dial_state.h"
#include "rgb_keys.h"
#include <string.h>
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zephyr/bluetooth/conn.h>
#include <zmk/split/central.h>
#endif

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

atomic_t sadie_rgb_color;

// Separate one-way messages prevent a received event being echoed to its sender.
struct dial_query { uint8_t version; };
ZMK_EVENT_DECLARE(dial_query);
ZMK_EVENT_DECLARE(dial_state);
ZMK_EVENT_IMPL(dial_query);
ZMK_EVENT_IMPL(dial_state);
ZMK_RELAY_EVENT_CENTRAL_TO_PERIPHERAL(dial_state, ds4, );
ZMK_RELAY_EVENT_PERIPHERAL_TO_CENTRAL(dial_query, dq4, );

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
ZMK_RELAY_EVENT_HANDLE(dial_query, dq4, );

static atomic_t force_send;
static void publish(struct k_work *work) {
    static struct dial_state previous = {255, 255, 255, 255};
    struct dial_state now = dial_current();
    if (!atomic_set(&force_send, 0) && now.base == previous.base &&
        now.action == previous.action && now.flags == previous.flags && now.layer == previous.layer &&
        !memcmp(&now.mac, &previous.mac, sizeof(now.mac))) return;
    atomic_set(&sadie_rgb_color, layer_color(now.layer, now.flags & INPUT_SHIFT));
    previous = now;
    raise_dial_state(now);
}
static K_WORK_DELAYABLE_DEFINE(publish_work, publish);

void dial_sync_changed(void) {
    // Coalesce layer transitions and avoid sending on every encoder step.
    k_work_reschedule(&publish_work, K_MSEC(35));
}

#if IS_ENABLED(CONFIG_ZMK_RGB_UNDERGLOW)
void rgb_resync(void);
#endif
static int requested(const zmk_event_t *eh) {
    if (as_dial_query(eh)->version == 4) {
#if IS_ENABLED(CONFIG_ZMK_RGB_UNDERGLOW)
        rgb_resync();
#endif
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
#include "bold_label.h"
#include "input_panel.h"
#include "num_grid.h"
#include "option_grid.h"
ZMK_RELAY_EVENT_HANDLE(dial_state, ds4, );

static struct k_spinlock mac_lock;
static struct mac_status display_mac;
static atomic_t snapshot = ATOMIC_INIT(-1);
static lv_color_t pixels[CANVAS_SIZE * CANVAS_SIZE];
static lv_obj_t *panel;
static void draw(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(slide_timer, draw);

static void draw(struct k_work *work) {
    k_spinlock_key_t key = k_spin_lock(&mac_lock);
    int value = atomic_get(&snapshot);
    struct mac_status mac = display_mac;
    k_spin_unlock(&mac_lock, key);
    int flags = value < 0 ? -1 : (value >> 16) & 255;
    int layer = value < 0 ? -1 : value & 255;
    bool grid = flags >= 0 && (flags & (INPUT_OPTION | INPUT_NUM));
    if (!panel) {
        panel = lv_canvas_create(lv_scr_act());
        if (!panel) return;
        lv_canvas_set_buffer(panel, pixels, 68, 68, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(panel, LV_ALIGN_TOP_LEFT, 0, 0);
    }
    static int last_layer = -1;
    static int64_t start = -1000;
    int64_t now = k_uptime_get();
    if (last_layer != layer) {
        start = last_layer >= 0 && layer >= 0 ? now : now-1000;
        last_layer = layer;
    }
    static const int offsets[] = {14, 8, 4, 1};
    int64_t step = (now-start)/40;
    slide_offset = step < ARRAY_SIZE(offsets) ? offsets[step] : 0;
    if (slide_offset) k_work_reschedule_for_queue(zmk_display_work_q(), &slide_timer, K_MSEC(40));
    draw_input(panel, pixels, flags, layer, grid, mac.ime);
    lv_canvas_fill_bg(panel, LVGL_BACKGROUND, LV_OPA_COVER);
    if (!grid) {
        bool show = flags >= 0 && !(flags & INPUT_WIN) && mac.app[0];
        if (show) draw_mac_status(panel, mac);
        draw_layer_title(panel, show ? 37 : 24, layer);
    }
    else if (flags & INPUT_OPTION) draw_option_grid(panel, true, flags & INPUT_SHIFT);
    else draw_num_grid(panel, true, flags & INPUT_SHIFT, false);
    rotate_canvas(panel, pixels);
}
static K_WORK_DEFINE(draw_work, draw);
static void orbit_tick(struct k_work *work) { draw(work); }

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
    raise_dial_query((struct dial_query){.version = 4});
    // GATT discovery and encryption can finish after the connection event.
    if (atomic_inc(&attempts) < 5) k_work_reschedule(&query_work, K_SECONDS(2));
}

static int connection(const zmk_event_t *eh) {
    atomic_set(&sadie_rgb_color, 0);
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
        k_spinlock_key_t key = k_spin_lock(&mac_lock);
        atomic_set(&sadie_rgb_color, layer_color(s.layer, s.flags & INPUT_SHIFT));
        display_mac = s.mac;
        atomic_set(&snapshot, (s.flags << 16) | s.layer);
        k_spin_unlock(&mac_lock, key);
        redraw();
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(dial_receive, received);
ZMK_SUBSCRIPTION(dial_receive, dial_state);
#endif
