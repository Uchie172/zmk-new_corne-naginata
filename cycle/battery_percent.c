#include <zephyr/logging/log.h>
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zephyr/bluetooth/conn.h>
#include <zmk/split/central.h>
#endif
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);
#include <zmk/event_manager.h>
#include <zmk/display.h>
#include "wave_window.h"
#include "util.h"

#include "motion.h"
static const uint8_t bolt[] = {1,3,6,6,12,31,6,6,12,8,16};
static lv_timer_t *timer;
static lv_obj_t *top_canvas;
static struct wave_window link_window = {.profile = -1};
static bool blink, moving;
static unsigned wave_phase;

static void update_timer(void) {
    if (!timer) return;
    bool active = wave_active(&link_window, k_uptime_get());
    if (active && !moving) {
        wave_phase = 0;
        lv_timer_ready(timer);
    }
    moving = active;
    if (moving || blink) lv_timer_resume(timer);
    else lv_timer_pause(timer);
}

// Only the central sees presses from both halves. Send a time budget, never
// a key position. A lost packet cannot leave the peripheral running forever.
struct wave_budget { uint16_t ms; };
ZMK_EVENT_DECLARE(wave_budget);
ZMK_EVENT_IMPL(wave_budget);
ZMK_RELAY_EVENT_CENTRAL_TO_PERIPHERAL(wave_budget, w65, );
static atomic_t input_end;
static void apply_input(struct k_work *work) {
    int64_t now = k_uptime_get();
    int32_t left = (int32_t)((uint32_t)atomic_get(&input_end) - (uint32_t)now);
    if (left <= 0 || left > INPUT_MS) return;
    wave_input(&link_window, now + left);
    update_timer();
}
static K_WORK_DEFINE(input_work, apply_input);

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zmk/events/position_state_changed.h>
static void renew(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(renew_work, renew);
static void renew(struct k_work *work) {
    static int64_t sent_until;
    int64_t now = k_uptime_get();
    int32_t left = (int32_t)((uint32_t)atomic_get(&input_end) - (uint32_t)now);
    if (left <= 0 || left > INPUT_MS || now + left <= sent_until) return;
    if (sent_until > now + RENEW_MS) {
        k_work_reschedule(&renew_work, K_MSEC(sent_until - now - RENEW_MS));
        return;
    }
    sent_until = now + left;
    raise_wave_budget((struct wave_budget){.ms = left});
}
static int wave_press(const zmk_event_t *eh) {
    if (as_zmk_position_state_changed(eh)->state) {
        atomic_set(&input_end, k_uptime_get_32() + INPUT_MS);
        k_work_schedule(&renew_work, K_NO_WAIT);
        if (zmk_display_is_initialized())
            k_work_submit_to_queue(zmk_display_work_q(), &input_work);
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(wave_keys, wave_press);
ZMK_SUBSCRIPTION(wave_keys, zmk_position_state_changed);
#else
ZMK_RELAY_EVENT_HANDLE(wave_budget, w65, );
static int wave_receive(const zmk_event_t *eh) {
    unsigned ms = as_wave_budget(eh)->ms;
    if (ms && ms <= INPUT_MS && zmk_display_is_initialized()) {
        atomic_set(&input_end, k_uptime_get_32() + ms);
        k_work_submit_to_queue(zmk_display_work_q(), &input_work);
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(wave_remote, wave_receive);
ZMK_SUBSCRIPTION(wave_remote, wave_budget);
#endif


// The stock widget rotates the canvas after drawing. Update only the two icons.
static void status_tick(lv_timer_t *t) {
    static unsigned phase;
    phase = (phase + 1) % 12;
    lv_img_dsc_t *img = lv_canvas_get_img(top_canvas);
    if (moving) {
        moving = wave_active(&link_window, k_uptime_get());
        int arcs = moving && wave_phase < 3 ? wave_phase + 1 : 3;
        wave_phase = (wave_phase + 1) % 6;
        if (!moving && !blink) lv_timer_pause(t);
        for (int y = 0; y < 20; y++)
            for (int x = 48; x < 68; x++)
                lv_img_buf_set_px_color(img, 67-y, x, wave_pixel(x,y,arcs) ?
                                        (LVGL_FOREGROUND) : (LVGL_BACKGROUND));
    }
    if (blink) {
        for (int y = 0; y < ARRAY_SIZE(bolt); y++)
            for (int col = 0; col < 5; col++)
                if (bolt[y] & (16 >> col))
                    lv_img_buf_set_px_color(img, 63-y, 41+col, phase % 4 < 2 ?
                                            (LVGL_FOREGROUND) : (LVGL_BACKGROUND));
    }
    lv_obj_invalidate(top_canvas);
}

void __wrap_draw_battery(lv_obj_t *canvas, const struct status_state *state) {
    lv_img_dsc_t *img = lv_canvas_get_img(canvas);
    unsigned pct = MIN(state->battery, 100);
    char percent[6];
    snprintk(percent, sizeof(percent), "%u%%", pct);
    lv_draw_label_dsc_t text;
    init_label_dsc(&text, LVGL_FOREGROUND, &lv_font_montserrat_14, LV_TEXT_ALIGN_LEFT);
    lv_canvas_draw_text(canvas, 2, 2, 39, &text, percent);
    top_canvas = canvas;
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    bool connected = state->selected_endpoint.transport == ZMK_TRANSPORT_BLE &&
            state->active_profile_connected && state->active_profile_bonded;
    wave_link(&link_window, connected ? state->active_profile_index : -1, k_uptime_get());
#else
    wave_link(&link_window, state->connected ? 0 : -1, k_uptime_get());
#endif
    blink = state->charging && pct < 100;
    if (!timer) timer = lv_timer_create(status_tick, 400, NULL);
    update_timer();
    if (state->charging) {
        // USB power indicator, independent of the measured charge percentage.

        for (int y = 0; y < ARRAY_SIZE(bolt); ++y) {
            for (int col = 0; col < 5; ++col) {
                if (bolt[y] & (16 >> col)) {
                    lv_img_buf_set_px_color(img, 41 + col, y + 4, LVGL_FOREGROUND);
                }
            }
        }
    }
}

// Keep the stock USB / pairing symbols, and use one shape for both
// the static and animated radio icon. All three elements end at row 14.
void __real_lv_canvas_draw_text(lv_obj_t *, lv_coord_t, lv_coord_t, lv_coord_t,
                                lv_draw_label_dsc_t *, const char *);
void __wrap_lv_canvas_draw_text(lv_obj_t *canvas, lv_coord_t x, lv_coord_t y, lv_coord_t width,
                                lv_draw_label_dsc_t *style, const char *text) {
    if (canvas == top_canvas && y == 0 && style->align == LV_TEXT_ALIGN_RIGHT &&
        style->font == &lv_font_montserrat_16) {
        if (!strcmp(text, LV_SYMBOL_WIFI)) {
            lv_img_dsc_t *img = lv_canvas_get_img(canvas);
            for (int row=0; row<20; row++)
                for (int col=48; col<68; col++)
                    if (wave_pixel(col,row,3))
                        lv_img_buf_set_px_color(img,col,row,LVGL_FOREGROUND);
            return;
        }
        lv_draw_label_dsc_t small = *style;
        small.font = &lv_font_montserrat_12;
        __real_lv_canvas_draw_text(canvas, x, 3, width-2, &small, text);
        return;
    }
    __real_lv_canvas_draw_text(canvas, x, y, width, style, text);
}
