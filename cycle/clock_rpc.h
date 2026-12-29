#pragma once
#include <zmk/studio/custom.h>
#include "clock_time.h"

// The RPC thread publishes a snapshot. Only the display queue touches LVGL.
static void set_host(struct mac_status mac, unsigned volume) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    host = mac;
    k_spin_unlock(&lock, key);
    atomic_set(&volume_level, volume);
    dial_sync_changed();
}
static struct sadie_time local_time;
static struct k_spinlock clock_lock;

static void minute_tick(struct k_work *work) {
    if (zmk_display_is_initialized()) refresh();
}
static K_WORK_DELAYABLE_DEFINE(clock_work, minute_tick);

static struct zmk_rpc_custom_subsystem_meta clock_meta = {
    .security = ZMK_STUDIO_RPC_HANDLER_SECURED,
};
ZMK_RPC_CUSTOM_SUBSYSTEM(sadie_panel, &clock_meta, sync_clock);

static bool sync_clock(const zmk_custom_CallRequest *req, pb_callback_t *res) {
    struct sadie_time sample;
    if (!set_time_packet(&sample, req->payload.bytes, req->payload.size, k_uptime_get()))
        return false;
    struct mac_status mac = {0};
    unsigned volume = AUDIO_OFFLINE;
    if (req->payload.size >= 8) mac.ime = req->payload.bytes[7];
    if (req->payload.size >= 17) {
        volume = req->payload.bytes[8];
        memcpy(mac.app, req->payload.bytes + 9, APP_LEN);
        if (!mac_valid(mac)) return false;
    }
    k_spinlock_key_t key = k_spin_lock(&clock_lock);
    local_time = sample;
    k_spin_unlock(&clock_lock, key);
    // Accept the v5 packet but ignore its trailing hostname.
    set_host(mac, volume);
    k_work_reschedule(&clock_work, K_NO_WAIT);
    return true;
}

static void draw_clock(void) {
    k_spinlock_key_t key = k_spin_lock(&clock_lock);
    struct sadie_time sample = local_time;
    k_spin_unlock(&clock_lock, key);
    if (!sample.valid) return;
    int64_t now = k_uptime_get();
    char text[10];
    clock_read(sample, now, text);
    lv_draw_label_dsc_t label;
    init_label_dsc(&label, LVGL_FOREGROUND, &lv_font_montserrat_18, LV_TEXT_ALIGN_CENTER);
    lv_canvas_draw_text(panel, 0, sample.year ? 44 : 35, 68, &label, text);
    if (sample.year) {
        date_read(sample, now, text);
        init_label_dsc(&label, LVGL_FOREGROUND, &lv_font_montserrat_12, LV_TEXT_ALIGN_CENTER);
        label.letter_space = -1;
        lv_canvas_draw_text(panel, 0, 27, 68, &label, text);
    }
    int64_t elapsed = sample.seconds*1000LL + now - sample.synced;
    k_work_reschedule(&clock_work, K_MSEC(60000 - elapsed%60000));
}
