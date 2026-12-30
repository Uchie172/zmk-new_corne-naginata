#pragma once
#include <zmk/studio/custom.h>
#include "clock_time.h"

// The RPC thread publishes a snapshot. Only the display queue touches LVGL.
#include "music_link.h"
static char app_name[65];
void music_changed(bool force);
#include <pb_encode.h>
static struct music_strip song;
// Expire app-specific shortcuts if Companion stops while the HID link stays up.
static int64_t profile_until;
static void expire_profile(struct k_work *work) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    bool stale = (host.profile || song.token) && k_uptime_get() >= profile_until;
    if (stale) {
        app_name[0] = 0;
        song.token = 0;
        host.profile = APP_OTHER;
        memset(host.app, 0, sizeof(host.app));
    }
    k_spin_unlock(&lock, key);
    if (stale) {
        music_changed(false);
        dial_sync_changed();
        if (zmk_display_is_initialized()) refresh();
    }
}
static K_WORK_DELAYABLE_DEFINE(profile_timeout, expire_profile);
static void set_host(struct mac_status mac, unsigned volume) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    host = mac;
    profile_until = k_uptime_get() + 75000;
    if (volume == AUDIO_OFFLINE) {
        app_name[0] = 0;
        song.token = 0;
    }
    k_spin_unlock(&lock, key);
    k_work_reschedule(&profile_timeout, K_SECONDS(75));
    music_changed(false);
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
ZMK_RPC_CUSTOM_SUBSYSTEM(sadie_view, &clock_meta, sync_clock);

static bool request_strip(pb_ostream_t *stream, const pb_field_t *field, void *const *arg) {
    const uint8_t need = 1;
    return pb_encode_tag_for_field(stream, field) && pb_encode_string(stream, &need, 1);
}

static bool sync_clock(const zmk_custom_CallRequest *req, pb_callback_t *res) {
    const uint8_t *p = req->payload.bytes;
    unsigned n = req->payload.size;
    if (n && p[0] == 8) {
        k_spinlock_key_t key = k_spin_lock(&lock);
        bool ok = music_append(&song,p,n,k_uptime_get());
        bool ready = ok && music_ready(&song);
        k_spin_unlock(&lock,key);
        if (ready) music_changed(false);
        return ok;
    }
    struct sadie_time sample;
    if (n < 22 || n > 78 || p[0] != 7 || !set_time_packet(&sample,p,22,k_uptime_get())) return false;
    struct mac_status mac = {.ime=p[7], .profile=p[17]};
    memcpy(mac.app,p+9,APP_LEN);
    for (unsigned i=22;i<n;i++) if (p[i]<32 || p[i]>126) return false;
    if (!mac_valid(mac)) return false;
    k_spinlock_key_t key = k_spin_lock(&clock_lock);
    local_time = sample;
    k_spin_unlock(&clock_lock,key);
    uint32_t token;
    memcpy(&token,p+18,4);
    key = k_spin_lock(&lock);
    memcpy(app_name,mac.app,8);
    memcpy(app_name+8,p+22,n-22);
    app_name[n-14]=0;
    if (song.token != token) {
        song.used = 0;
        song.token = token;
    }
    if (token && !music_ready(&song)) res->funcs.encode = request_strip;
    k_spin_unlock(&lock,key);
    set_host(mac,p[8]);
    k_work_reschedule(&clock_work,K_NO_WAIT);
    return true;
}


void view_clock(uint8_t out[6]) {
    k_spinlock_key_t key=k_spin_lock(&clock_lock);
    struct sadie_time t=local_time;
    k_spin_unlock(&clock_lock,key);
    if (!t.valid) return;
    t=rolled_time(t,k_uptime_get());
    out[0]=t.seconds/3600;
    out[1]=t.seconds/60%60;
    out[2]=t.seconds%60;
    out[3]=t.year-2000;
    out[4]=t.month;
    out[5]=t.day;
}

uint32_t view_strip(struct strip_piece *piece, unsigned off, unsigned *size) {
    k_spinlock_key_t key=k_spin_lock(&lock);
    uint32_t token=music_ready(&song) ? song.token : 0;
    *size=token ? strip_size(&song) : 0;
    if (off<*size) strip_read(&song,piece,off);
    k_spin_unlock(&lock,key);
    return token;
}
