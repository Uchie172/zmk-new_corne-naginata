#define DT_DRV_COMPAT uchie_dial
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/events/endpoint_changed.h>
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
#include "edit_data.h"
#include "tile_preview.h"
#include "guide.h"
#include <zmk/endpoints.h>
#include "option_view.h"
#include "notice.h"

#include <zmk/rgb_underglow.h>

#include <zmk/hid.h>

static struct mac_status host;
static atomic_t volume_level = ATOMIC_INIT(AUDIO_OFFLINE);
static struct menu menu;
static struct k_spinlock lock;
static const uint8_t fn_layers[] = DT_INST_PROP(0, fn_layers);
static const char *const names[] = {"VOL", "PAGE", "ZOOM", "TRACK", "AUTO"};
static lv_color_t pixels[CANVAS_SIZE * CANVAS_SIZE];
static lv_obj_t *panel;

struct dial_state dial_current(void) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    struct menu m = menu;
    struct mac_status mac = host;
    k_spin_unlock(&lock, key);
    struct dial_state state = {.base = m.mode, .action = m.mode, .mac = mac};
    state.flags = input_mode(zmk_keymap_layer_active(DT_INST_PROP(0, windows_layer)),
                             zmk_keymap_layer_active(DT_INST_PROP(0, windows_nag_layer)),
                             zmk_keymap_layer_active(DT_INST_PROP(0, mac_nag_layer)));
    int top = zmk_keymap_highest_layer_active();
    state.layer = zmk_keymap_layer_index_to_id(top);
    for (int i = top; i >= 0; i--) {
        zmk_keymap_layer_id_t id = zmk_keymap_layer_index_to_id(i);
        if (id == ZMK_KEYMAP_LAYER_ID_INVAL || !zmk_keymap_layer_active(id)) continue;
        int action = dial_action_for(id, m.mode, m.page != CLOSED);
        if (action >= 0) {
            state.action = action;
            unsigned mods = zmk_hid_get_explicit_mods();
            if (mods) state.flags |= INPUT_MOD;
            // Preserve the Companion's display IDs without activating a keymap layer.
            if (mods && (state.layer==1 || state.layer==9))
                state.layer=(mods & ~(MOD_LSFT | MOD_RSFT)) ? 13 : 19;
            state.flags = grid_flags(state.flags, id, mods & (MOD_LALT | MOD_RALT),
                                     mods & (MOD_LSFT | MOD_RSFT));
            break;
        }
    }
    return state;
}

#define MAC_NAV DT_PROP_BY_IDX(DT_NODELABEL(mac_nav_cycle), reset_layers, 0)
#define WIN_NAV DT_PROP_BY_IDX(DT_NODELABEL(win_nav_cycle), reset_layers, 0)
static atomic_t mac_tile, win_tile;
static void refresh(void);
static atomic_t overlay_peek;
static atomic_t edit_pending, edit_visible;
unsigned dial_edit(unsigned layer) {
    return layer==1 || layer==9 ? atomic_get(&edit_visible) : 0;
}
#if IS_ENABLED(CONFIG_ZMK_STUDIO_RPC)
#include "clock_rpc.h"
#include "overlay_rpc.h"
#else
static inline void overlay_changed(void) {}
#endif
// Delay the guide only. Quick chords keep the normal screen and lighting.
static void show_edit(struct k_work *work) {
    unsigned mode=atomic_get(&edit_pending);
    if (atomic_set(&edit_visible,mode)==mode) return;
    dial_sync_changed();
    overlay_changed();
    if (zmk_display_is_initialized()) refresh();
}
static K_WORK_DELAYABLE_DEFINE(edit_timer,show_edit);
void naginata_edit_changed(uint8_t mode) {
    atomic_set(&edit_pending,mode);
    k_work_reschedule(&edit_timer,mode ? K_MSEC(NG_GUIDE_DELAY) : K_NO_WAIT);
}
#include "volume_overlay.h"

void tile_preview_update(uint8_t layer, unsigned cursor) {
    if (layer != MAC_NAV && layer != WIN_NAV) return;
    atomic_set(layer == WIN_NAV ? &win_tile : &mac_tile, cursor);
    if (zmk_display_is_initialized()) refresh();
}

static void tile_tick(struct k_work *work) { refresh(); }
static K_WORK_DELAYABLE_DEFINE(tile_timer, tile_tick);

static void draw_tile(void) {
    bool windows = zmk_keymap_layer_active(WIN_NAV);
    if (!windows && !zmk_keymap_layer_active(MAC_NAV)) return;
    if (dial_current().action != TILE) return;
    unsigned cursor = atomic_get(windows ? &win_tile : &mac_tile);
    enum layout shape = tile_for(windows, cursor);
    static enum layout previous;
    static int64_t start;
    int64_t now = k_uptime_get();
    if (previous != shape) {
        previous = shape;
        start = now;
    }
    if (shape == NO_TILE) return;
    int step = shape == READY || now-start >= 160 ? 5 : 1+(now-start)/40;
    if (step < 5) k_work_reschedule_for_queue(zmk_display_work_q(), &tile_timer, K_MSEC(40));
    lv_img_dsc_t *img = lv_canvas_get_img(panel);
    for (int y = 0; y < 30; ++y) {
        for (int x = 0; x < 54; ++x) {
            if (tile_motion(shape, x, y, step))
                lv_img_buf_set_px_color(img, x + 7, y + 29, LVGL_FOREGROUND);
        }
    }
    // A small index bar for each candidate, thick for the last command sent.
    int count = windows ? 3 : 4;
    for (int i = 0; i < count; ++i) {
        for (int x = 0; x < 9; ++x) {
            int left = 34 - count * 6 + i * 12 + 1;
            lv_img_buf_set_px_color(img, left + x, 63, LVGL_FOREGROUND);
            if (cursor == i + 1)
                lv_img_buf_set_px_color(img, left + x, 64, LVGL_FOREGROUND);
        }
    }
}

#if IS_ENABLED(CONFIG_ZMK_RGB_UNDERGLOW)
static struct notice rgb_notice;
static void expire_notice(struct k_work *work) {
    if (zmk_display_is_initialized()) refresh();
}
static K_WORK_DELAYABLE_DEFINE(expiry, expire_notice);

void show_notice(enum notice_kind kind) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    rgb_notice = notice_start(kind, k_uptime_get());
    k_spin_unlock(&lock, key);
    k_work_reschedule(&expiry, K_MSEC(3000));
    if (zmk_display_is_initialized()) refresh();
}

static bool draw_rgb_notice(void) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    struct notice n = rgb_notice;
    k_spin_unlock(&lock, key);
    if (!notice_visible(n, k_uptime_get())) return false;
    bool on;
    if (zmk_rgb_underglow_get_state(&on)) return false;
    static const char *const effects[] = {"SOLID", "BREATHE", "SPECTRUM", "SWIRL"};
    unsigned effect = zmk_rgb_underglow_calc_effect(0);
    const char *mode = effect < ARRAY_SIZE(effects) ? effects[effect] : "RGB";
    struct zmk_led_hsb color = zmk_rgb_underglow_calc_sat(0);
    // Temporarily use the BT strip to keep both the effect name and all three bars.
    lv_canvas_fill_bg(panel, LVGL_BACKGROUND, LV_OPA_COVER);
    lv_draw_label_dsc_t label;
    init_label_dsc(&label, LVGL_FOREGROUND, &lv_font_unscii_8, LV_TEXT_ALIGN_CENTER);
    lv_canvas_draw_text(panel, 0, 1, 68, &label, on ? "RGB ON" : "RGB OFF");
    lv_canvas_draw_text(panel, 0, 12, 68, &label,
                        n.kind == NOTICE_FASTER ? "SPEED +" :
                        n.kind == NOTICE_SLOWER ? "SPEED -" : mode);
    lv_draw_rect_dsc_t ink, paper;
    init_rect_dsc(&ink, LVGL_FOREGROUND);
    init_rect_dsc(&paper, LVGL_BACKGROUND);
    const char *keys[] = {"H", "S", "B"};
    unsigned values[] = {color.h, color.s, color.b};
    for (int i = 0; i < 3; i++) {
        int y = 25 + 14*i;
        unsigned width = bar_width(values[i], i ? 100 : 360);
        lv_canvas_draw_text(panel, 0, y, 12, &label, keys[i]);
        lv_canvas_draw_rect(panel, 13, y, 54, 9, &ink);
        lv_canvas_draw_rect(panel, 14, y+1, 52, 7, &paper);
        if (width) lv_canvas_draw_rect(panel, 15, y+2, width, 5, &ink);
    }
    return true;
}
#endif

void logo_layout(bool small);
static lv_obj_t *transport;
// Copy the transport row out of the scratch canvas before painting the app name.
static void draw_profiles(bool compact) {
    BUILD_ASSERT(ZMK_BLE_PROFILE_COUNT == 5);
    lv_draw_rect_dsc_t ink,paper;
    init_rect_dsc(&ink,LVGL_FOREGROUND);
    init_rect_dsc(&paper,LVGL_BACKGROUND);
    lv_draw_label_dsc_t label;
    init_label_dsc(&label,LVGL_FOREGROUND,&lv_font_montserrat_14,LV_TEXT_ALIGN_CENTER);
    int active=zmk_ble_active_profile_index();
    bool usb=zmk_endpoints_selected().transport==ZMK_TRANSPORT_USB;
    static lv_color_t row[20*68];
    if (!transport) {
        transport=lv_canvas_create(lv_scr_act());
        if (!transport) return;
        lv_canvas_set_buffer(transport,row,20,68,LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(transport,LV_ALIGN_TOP_LEFT,120,0);
        if (compact) lv_obj_add_flag(transport,LV_OBJ_FLAG_HIDDEN);
    }
    label.font=&lv_font_montserrat_12;
    lv_canvas_draw_text(panel,0,2,usb ? 68 : 27,&label,usb ? "USB" : "BLE");
    if (!usb) for (int i=0;i<5;i++) {
        lv_canvas_draw_rect(panel,29+8*i,7,6,6,&ink);
        if (active!=i) lv_canvas_draw_rect(panel,30+8*i,8,4,4,&paper);
    }
    blit_rows(row,20,0,pixels,20);
    lv_obj_invalidate(transport);
    lv_canvas_fill_bg(panel,LVGL_BACKGROUND,LV_OPA_COVER);
    label.font=&lv_font_montserrat_14;
    struct dial_state current=dial_current();
    if (current.action==TILE) draw_tile();
    else {
#if IS_ENABLED(CONFIG_ZMK_STUDIO_RPC)
        char name[sizeof(app_name)];
        k_spinlock_key_t key=k_spin_lock(&lock);
        memcpy(name,app_name,sizeof(name));
        k_spin_unlock(&lock,key);
        static char previous[sizeof(name)];
        static int64_t start;
        if (strcmp(name,previous)) {
            memcpy(previous,name,sizeof(name));
            start=k_uptime_get();
        }
        if (!(current.flags & INPUT_WIN) && name[0]) {
            // BASE: logo ends at y=80, dial border starts at 137, panel starts at 68.
            label.font=&lv_font_montserrat_12;
            const int app_y=(81+137-label.font->line_height)/2-68;
            int width=lv_txt_get_width(name,strlen(name),label.font,0,LV_TEXT_FLAG_NONE);
            if (width>64) {
                label.align=LV_TEXT_ALIGN_LEFT;
                int offset=music_offset(width,k_uptime_get()-start);
                lv_canvas_draw_text(panel,2-offset,app_y,width+2,&label,name);
                k_work_reschedule(&clock_work,K_MSEC(MUSIC_FRAME_MS));
            } else lv_canvas_draw_text(panel,0,app_y,68,&label,name);
        }
#endif
#if IS_ENABLED(CONFIG_ZMK_RGB_UNDERGLOW)
        draw_rgb_notice();
#endif
    }
    rotate_canvas(panel, pixels);
}

// Only 24 rows of the stock bottom widget are visible. Use the middle canvas
// as scratch space before painting its contents, then rotate into the footer.
static void draw_dial_badge(void) {
    static const char *const labels[ACTION_COUNT] = {
        "VOL", "PAGE", "ZOOM", "TRACK", "AUTO", "SPACE", "TILE", "SEEK", "RGB", "MENU"
    };
    static lv_color_t footer[68 * 24];
    static lv_obj_t *badge;
    static unsigned previous;
    struct dial_state state = dial_current();
    unsigned action = state.action;
    unsigned profile = (state.flags & INPUT_WIN) ? APP_OTHER : state.mac.profile;
    unsigned badge_id = action == SMART_DIAL ? action + profile*ACTION_COUNT : action;
    if (state.layer==18) badge_id += (APP_COUNT+1)*ACTION_COUNT;
    if (badge && previous == badge_id) return;
    if (!badge) {
        badge = lv_canvas_create(lv_scr_act());
        if (!badge) return;
        lv_canvas_set_buffer(badge, footer, 24, 68, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(badge, LV_ALIGN_TOP_LEFT, 0, 0);
    }
    previous = badge_id;
    lv_canvas_fill_bg(panel, LVGL_BACKGROUND, LV_OPA_COVER);
    lv_draw_rect_dsc_t ink;
    init_rect_dsc(&ink, LVGL_FOREGROUND);
    ink.bg_opa = LV_OPA_TRANSP;
    ink.border_color = LVGL_FOREGROUND;
    ink.border_width = 1;
    ink.border_opa = LV_OPA_COVER;
    lv_canvas_draw_rect(panel, 1, 1, 66, 22, &ink);
    lv_draw_label_dsc_t label;
    init_label_dsc(&label, LVGL_FOREGROUND, &lv_font_montserrat_14, LV_TEXT_ALIGN_CENTER);
    const char *text = action == SMART_DIAL ? smart_name(profile) : labels[action];
    if (action == SMART_DIAL) lv_canvas_draw_rect(panel, 4, 5, 3, 14, &ink);
    if (action==BRIGHT) {
        label.font=&lv_font_unscii_8;
        label.letter_space=-1;
        lv_canvas_draw_text(panel,2,3,64,&label,"RGB BRT");
        settings_text(pixels,12,13,"HOLD 1.5s FW");
    } else if (action==ARROWS) {
        label.font=&lv_font_unscii_8;
        label.letter_space=-1;
        lv_canvas_draw_text(panel,2,3,64,&label,state.layer==18 ? "SEEK 10s" : "SEEK 15s");
        lv_canvas_draw_text(panel,2,13,64,&label,"PUSH Play");
    } else lv_canvas_draw_text(panel, 2, (24 - label.font->line_height)/2, 64, &label, text);
    for (int y = 0; y < 24; y++)
        for (int x = 0; x < 68; x++)
            footer[x * 24 + 23 - y] = pixels[y * 68 + x];
    lv_obj_invalidate(badge);
}

static void render(struct k_work *work) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    struct menu m = menu;
    k_spin_unlock(&lock, key);
    if (!panel) {
        panel = lv_canvas_create(lv_scr_act());
        if (!panel) return;
        lv_canvas_set_buffer(panel, pixels, 68, 68, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(panel, LV_ALIGN_TOP_LEFT, 24, 0);
    }
    struct dial_state current = dial_current();
    bool compact=m.page!=CLOSED || (current.flags & INPUT_OPTION);
#if IS_ENABLED(CONFIG_ZMK_RGB_UNDERGLOW)
    key=k_spin_lock(&lock);
    compact |= notice_visible(rgb_notice,k_uptime_get());
    k_spin_unlock(&lock,key);
#endif
    if (transport) {
        if (compact) lv_obj_add_flag(transport,LV_OBJ_FLAG_HIDDEN);
        else lv_obj_clear_flag(transport,LV_OBJ_FLAG_HIDDEN);
    }
    logo_layout(compact);
    draw_dial_badge();
    bool preview=current.action==TILE && atomic_get((current.flags & INPUT_WIN) ? &win_tile : &mac_tile);
    bool show_guide = (current.flags & INPUT_OPTION) || guide_list(current.layer,false) ||
                      has_guide(current.layer);
    if (draw_overlay(m.page==CLOSED && !preview && show_guide,current)) return;
    lv_canvas_fill_bg(panel, LVGL_BACKGROUND, LV_OPA_COVER);
    if (m.page == CLOSED) {
        draw_profiles(compact);
        return;
    }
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

static int profile_changed(const zmk_event_t *eh) {
#if IS_ENABLED(CONFIG_ZMK_STUDIO_RPC)
    // The clock can keep running, but the last Mac input source belongs to one host.
    if (as_zmk_endpoint_changed(eh) || as_zmk_ble_active_profile_changed(eh)) {
        atomic_set(&overlay_lease,0);
        set_host((struct mac_status){0}, AUDIO_OFFLINE);
    }
#endif
    if (zmk_display_is_initialized()) refresh();
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(dial_profiles, profile_changed);
ZMK_SUBSCRIPTION(dial_profiles, zmk_ble_active_profile_changed);
ZMK_SUBSCRIPTION(dial_profiles, zmk_endpoint_changed);

static void first_profiles(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(profile_start, first_profiles);
static void first_profiles(struct k_work *work) {
    if (zmk_display_is_initialized()) refresh();
    else if (k_uptime_get() < 5000) k_work_reschedule(&profile_start, K_MSEC(250));
}
static int start_profiles(void) {
    k_work_schedule(&profile_start, K_MSEC(250));
    return 0;
}
SYS_INIT(start_profiles, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

static int layer_changed(const zmk_event_t *eh) {
    overlay_changed();
    const struct zmk_layer_state_changed *ev = as_zmk_layer_state_changed(eh);
    if (!ev->state && (ev->layer == fn_layers[0] || ev->layer == fn_layers[1])) {
        k_spinlock_key_t key = k_spin_lock(&lock);
        bool visible = menu.page != CLOSED;
        menu.page = CLOSED;
        k_spin_unlock(&lock, key);
        if (visible) refresh();
    }
    if (zmk_display_is_initialized()) refresh();
    dial_sync_changed();
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(dial_layers, layer_changed);
ZMK_SUBSCRIPTION(dial_layers, zmk_layer_state_changed);

static uint32_t smart_key(unsigned app, bool back, bool click) {
    switch (app) {
    case APP_FINDER: return click ? SPACE : back ? UP : DOWN;
    case APP_SAFARI: case APP_CHROME:
        return click ? LG(W) : back ? LC(LS(TAB)) : LC(TAB);
    case APP_CODE: return click ? LG(LS(P)) : back ? LG(LS(LBKT)) : LG(LS(RBKT));
    case APP_PS: return click ? LG(Z) : back ? LBKT : RBKT;
    case APP_PREVIEW: return click ? LG(N1) : back ? LG(MINUS) : LG(PLUS);
    case APP_MUSIC: return click ? C_PLAY_PAUSE : 0;
    default: return 0;
    }
}
static uint32_t held[6];
static int press(struct zmk_behavior_binding *b, struct zmk_behavior_binding_event e) {
    unsigned action = b->param1;
    if (action == 6) {
        atomic_set(&overlay_peek,1);
        overlay_changed();
        return 0;
    }
    if (action > 5) return -EINVAL;
    if (action >= 2 && action <= 4 && !zmk_keymap_layer_active(fn_layers[0]) &&
        !zmk_keymap_layer_active(fn_layers[1])) return 0;
    if (action == 4 && !zmk_display_is_initialized()) return 0;
    int active = zmk_ble_active_profile_index();
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (action == 4 || ((action == 2 || action == 3) && menu.page != CLOSED)) {
        int profile = -1;
        if (action == 4) profile = menu_click(&menu, active);
        else menu_turn(&menu, action == 3, ZMK_BLE_PROFILE_COUNT);
        k_spin_unlock(&lock, key);
        if (profile >= 0 && profile != active) zmk_ble_prof_select(profile);
        refresh();
        if (action == 4) { dial_sync_changed(); overlay_changed(); }
        return 0;
    }
    enum mode mode = action == 2 || action == 3 ? PAGE_KEYS : menu.mode;
    unsigned app = host.profile;
    k_spin_unlock(&lock, key);
    bool win = zmk_keymap_layer_active(DT_INST_PROP(0, windows_layer)) ||
               zmk_keymap_layer_active(DT_INST_PROP(0, windows_nag_layer));
    bool back = action & 1;
    uint32_t code = mode == SMART_DIAL && !win ? smart_key(app, back, action == 5) : 0;
    if (!code && action == 5) code = K_MUTE;
    if (!code) switch (mode) {
    case PAGE_KEYS: code = back ? PG_UP : PAGE_DOWN; break;
    case TRACK: code = back ? C_PREV : C_NEXT; break;
    case ZOOM: code = win ? (back ? LC(MINUS) : LC(PLUS)) : (back ? LG(MINUS) : LG(PLUS)); break;
    default:
        if (!win) volume_turn();
        code = back ? C_VOLUME_DOWN : C_VOLUME_UP;
        break;
    }
    held[action] = code;
    return raise_zmk_keycode_state_changed_from_encoded(code, true, e.timestamp);
}

static int release(struct zmk_behavior_binding *b, struct zmk_behavior_binding_event e) {
    if (b->param1 == 6) {
        atomic_set(&overlay_peek,0);
        overlay_changed();
        return 0;
    }
    if (b->param1 >= ARRAY_SIZE(held)) return 0;
    uint32_t code = held[b->param1];
    held[b->param1] = 0;
    return code ? raise_zmk_keycode_state_changed_from_encoded(code, false, e.timestamp) : 0;
}
static const struct behavior_driver_api api = {.binding_pressed = press, .binding_released = release};
BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);

// Wait for the HID listener, including on release when the grid must disappear.
static void grid_changed(struct k_work *work) {
    overlay_changed();
    if (zmk_display_is_initialized()) refresh();
    dial_sync_changed();
}
static K_WORK_DELAYABLE_DEFINE(grid_work, grid_changed);
static int on_grid_mod(const zmk_event_t *eh) {
    const struct zmk_keycode_state_changed *ev = as_zmk_keycode_state_changed(eh);
    if (ev->usage_page == HID_USAGE_KEY && ev->keycode >= 0xe0 && ev->keycode <= 0xe7)
        k_work_reschedule(&grid_work, K_MSEC(10));
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(grid_mod, on_grid_mod);
ZMK_SUBSCRIPTION(grid_mod, zmk_keycode_state_changed);
