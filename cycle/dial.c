#define DT_DRV_COMPAT uchie_dial
#include <zephyr/kernel.h>
#include <zephyr/bluetooth/conn.h>
#include <drivers/behavior.h>
#include <zmk/ble.h>
#include <zmk/display.h>
#include <zmk/keymap.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/keycode_state_changed.h>
#include <dt-bindings/zmk/keys.h>
#include "util.h"
#include "dial_state.h"

static struct menu menu;
static struct k_spinlock lock;
static const uint8_t fn_layers[] = DT_INST_PROP(0, fn_layers);
static const char *const names[] = {"VOL", "PAGE", "ZOOM", "TRACK"};
static lv_color_t pixels[CANVAS_SIZE * CANVAS_SIZE];
static lv_obj_t *panel;

struct dial_state dial_current(void) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    struct menu m = menu;
    k_spin_unlock(&lock, key);
    struct dial_state state = {.base = m.mode, .action = m.mode};
    state.flags = input_mode(zmk_keymap_layer_active(DT_INST_PROP(0, windows_layer)),
                             zmk_keymap_layer_active(DT_INST_PROP(0, windows_nag_layer)),
                             zmk_keymap_layer_active(DT_INST_PROP(0, mac_nag_layer)));
    for (int i = zmk_keymap_highest_layer_active(); i >= 0; i--) {
        zmk_keymap_layer_id_t id = zmk_keymap_layer_index_to_id(i);
        if (id == ZMK_KEYMAP_LAYER_ID_INVAL || !zmk_keymap_layer_active(id)) continue;
        int action = dial_action_for(id, m.mode, m.page != CLOSED);
        if (action >= 0) {
            state.action = action;
            break;
        }
    }
    return state;
}

static void render(struct k_work *work) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    struct menu m = menu;
    k_spin_unlock(&lock, key);
    if (m.page == CLOSED) {
        if (panel) lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (!panel) {
        panel = lv_canvas_create(lv_scr_act());
        lv_canvas_set_buffer(panel, pixels, 68, 68, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(panel, LV_ALIGN_TOP_LEFT, 24, 0);
    }
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_HIDDEN);
    lv_canvas_fill_bg(panel, LVGL_BACKGROUND, LV_OPA_COVER);
    lv_draw_label_dsc_t small, big;
    lv_draw_rect_dsc_t ink;
    init_rect_dsc(&ink, LVGL_FOREGROUND);
    init_label_dsc(&small, LVGL_FOREGROUND, &lv_font_unscii_8, LV_TEXT_ALIGN_CENTER);
    init_label_dsc(&big, LVGL_BACKGROUND, &lv_font_montserrat_14, LV_TEXT_ALIGN_CENTER);
    bool root = m.page == ROOT;
    const char *title = root ? "MENU" : m.bluetooth ? "PROFILE" : "DIAL";
    char number[] = "BT 1";
    number[3] += m.choice;
    const char *value = root ? (m.choice ? "BT" : "DIAL") :
                        m.bluetooth ? number : names[m.choice];
    const char *hint = m.page == DONE ? "SET" : root ? "OPEN" : "SELECT";
    if (m.page == PROFILE) {
        hint = zmk_ble_profile_is_open(m.choice) ? "EMPTY" :
               zmk_ble_profile_is_connected(m.choice) ? "ONLINE" : "PAIRED";
    }
    lv_canvas_draw_text(panel, 0, 3, 68, &small, title);
    lv_canvas_draw_rect(panel, 2, 15, 64, 24, &ink);
    lv_canvas_draw_text(panel, 2, 18, 64, &big, value);
    int count = root ? 2 : m.bluetooth ? ZMK_BLE_PROFILE_COUNT : MODE_COUNT;
    for (int i = 0; i < count; i++) {
        int x = 34 - count * 6 + i * 12;
        lv_canvas_draw_rect(panel, x + 1, 44, 10, i == m.choice ? 5 : 1, &ink);
    }
    lv_canvas_draw_text(panel, 0, 55, 68, &small, hint);
    rotate_canvas(panel, pixels);
}
K_WORK_DEFINE(dial_work, render);
static void refresh(void) {
    k_work_submit_to_queue(zmk_display_work_q(), &dial_work);
}

static int layer_changed(const zmk_event_t *eh) {
    const struct zmk_layer_state_changed *ev = as_zmk_layer_state_changed(eh);
    if (!ev->state && (ev->layer == fn_layers[0] || ev->layer == fn_layers[1])) {
        k_spinlock_key_t key = k_spin_lock(&lock);
        bool visible = menu.page != CLOSED;
        menu.page = CLOSED;
        k_spin_unlock(&lock, key);
        if (visible) refresh();
    }
    dial_sync_changed();
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(dial_layers, layer_changed);
ZMK_SUBSCRIPTION(dial_layers, zmk_layer_state_changed);

static uint32_t held[4];
static int press(struct zmk_behavior_binding *b, struct zmk_behavior_binding_event e) {
    unsigned action = b->param1;
    if (action > 4) return -EINVAL;
    if (action >= 2 && !zmk_keymap_layer_active(fn_layers[0]) &&
        !zmk_keymap_layer_active(fn_layers[1])) return 0;
    if (action == 4 && !zmk_display_is_initialized()) return 0;
    int active = zmk_ble_active_profile_index();
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (action == 4 || (action >= 2 && menu.page != CLOSED)) {
        int profile = -1;
        if (action == 4) profile = menu_click(&menu, active);
        else menu_turn(&menu, action == 3, ZMK_BLE_PROFILE_COUNT);
        k_spin_unlock(&lock, key);
        if (profile >= 0 && profile != active) zmk_ble_prof_select(profile);
        refresh();
        if (action == 4) dial_sync_changed();
        return 0;
    }
    enum mode mode = action >= 2 ? PAGE_KEYS : menu.mode;
    k_spin_unlock(&lock, key);
    bool win = zmk_keymap_layer_active(DT_INST_PROP(0, windows_layer));
    bool back = action & 1;
    uint32_t code;
    switch (mode) {
    case PAGE_KEYS: code = back ? PG_UP : PAGE_DOWN; break;
    case TRACK: code = back ? C_PREV : C_NEXT; break;
    case ZOOM: code = win ? (back ? LC(MINUS) : LC(PLUS)) : (back ? LG(MINUS) : LG(PLUS)); break;
    default: code = back ? C_VOLUME_DOWN : C_VOLUME_UP; break;
    }
    held[action] = code;
    return raise_zmk_keycode_state_changed_from_encoded(code, true, e.timestamp);
}

static int release(struct zmk_behavior_binding *b, struct zmk_behavior_binding_event e) {
    if (b->param1 >= ARRAY_SIZE(held)) return 0;
    uint32_t code = held[b->param1];
    held[b->param1] = 0;
    return code ? raise_zmk_keycode_state_changed_from_encoded(code, false, e.timestamp) : 0;
}
static const struct behavior_driver_api api = {.binding_pressed = press, .binding_released = release};
BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);
