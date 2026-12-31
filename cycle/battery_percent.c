#include <zephyr/logging/log.h>
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zephyr/bluetooth/conn.h>
#include <zmk/split/central.h>
#endif
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);
#include "util.h"
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zmk/usb.h>
#endif
enum { BOLT_X = 60 };
static const uint8_t bolt[] = {1,3,6,6,12,31,6,6,12,8,16};
static lv_timer_t *timer;
static lv_obj_t *top_canvas;
static bool blink;

static void status_tick(lv_timer_t *t) {
    static unsigned phase;
    phase = (phase + 1) % 12;
    lv_img_dsc_t *img = lv_canvas_get_img(top_canvas);
    if (blink) {
        for (int y = 0; y < ARRAY_SIZE(bolt); y++)
            for (int col = 0; col < 5; col++)
                if (bolt[y] & (16 >> col))
                    lv_img_buf_set_px_color(img, 63-y, BOLT_X+col, phase % 4 < 2 ?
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
    const int link_x = state->charging ? 44 : 52;
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    bool connected=state->selected_endpoint.transport==ZMK_TRANSPORT_USB ?
        zmk_usb_is_hid_ready() : state->active_profile_connected;
#else
    bool connected=state->connected;
    if (connected) {
        // Interlocking links indicate the connection between the two halves.
        static const uint16_t link[]={0x007c,0x00c6,0x0183,0x0303,0x0366,0x00cc,
                                      0x0198,0x0330,0x066c,0x0c0c,0x0c18,0x0630,0x03e0};
        for (int y=0;y<13;y++) for (int x=0;x<12;x++)
            if (link[y]&BIT(11-x)) lv_img_buf_set_px_color(img,link_x+x,3+y,LVGL_FOREGROUND);
    }
#endif
    if (!connected) lv_canvas_draw_text(canvas,link_x,2,15,&text,"X");
    blink = state->charging && pct < 100;
    if (!timer) timer = lv_timer_create(status_tick, 400, NULL);
    if (timer) {
        if (blink) lv_timer_resume(timer);
        else lv_timer_pause(timer);
    }
    if (state->charging) {
        // USB power indicator, independent of the measured charge percentage.

        for (int y = 0; y < ARRAY_SIZE(bolt); ++y) {
            for (int col = 0; col < 5; ++col) {
                if (bolt[y] & (16 >> col)) {
                    lv_img_buf_set_px_color(img, BOLT_X + col, y + 4, LVGL_FOREGROUND);
                }
            }
        }
    }
}

// The connection indicator is painted with the battery above.
void __real_lv_canvas_draw_text(lv_obj_t *, lv_coord_t, lv_coord_t, lv_coord_t,
                                lv_draw_label_dsc_t *, const char *);
void __wrap_lv_canvas_draw_text(lv_obj_t *canvas, lv_coord_t x, lv_coord_t y, lv_coord_t width,
                                lv_draw_label_dsc_t *style, const char *text) {
    if (canvas == top_canvas && y == 0 && style->align == LV_TEXT_ALIGN_RIGHT &&
        style->font == &lv_font_montserrat_16) {
        return;
    }
    __real_lv_canvas_draw_text(canvas, x, y, width, style, text);
}
