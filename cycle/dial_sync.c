#include <zephyr/logging/log.h>
#include <zmk/event_manager.h>
#include "dial_state.h"
#include "edit_data.h"
#include "clock_time.h"
#include "music_link.h"
#include "rgb_keys.h"
#include "rgb_motion.h"
#include <string.h>
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zephyr/bluetooth/conn.h>
#include <zmk/split/central.h>
#endif

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

atomic_t sadie_rgb_color, sadie_fx;

static void sync_fx(struct dial_state s,unsigned edit) {
    unsigned flags = FX_LINK | (edit ? FX_EDIT : 0);
    if (s.flags & INPUT_MOD) flags |= FX_MOD;
    if (s.flags & INPUT_NAG) flags |= FX_NAG;
    if ((s.flags & INPUT_NUM) && (s.flags & INPUT_SHIFT)) flags |= FX_NUM_SHIFT;
    if (!(s.flags & INPUT_WIN) && s.mac.ime) flags |= FX_IME | (s.mac.ime >= 2 ? FX_JP : 0);
    atomic_set(&sadie_fx, flags);
}

static uint32_t dial_color(struct dial_state s,unsigned edit) {
    static const uint32_t colors[]=NG_EDIT_COLORS;
    if (edit && edit<ARRAY_SIZE(colors))
        return (edit>=3)==IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) ? colors[edit] : LAYER_DARK;
    if ((s.layer==5 || s.layer==6 || s.layer==17 || s.layer==18) && !IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)) return LAYER_DARK;
    uint32_t layer = layer_color(s.layer, s.flags & INPUT_SHIFT);
    if (layer || (s.flags & INPUT_WIN)) return layer;
    uint32_t color = app_color(s.mac.profile);
    return color ? color | APP_TINT : 0;
}

// Separate one-way messages prevent a received event being echoed to its sender.
struct dial_query { uint8_t version; };
ZMK_EVENT_DECLARE(dial_query);
struct view_state {
    uint8_t base,action,flags,layer,ime,profile,mods,time[6];
};
ZMK_EVENT_DECLARE(view_state);
ZMK_EVENT_DECLARE(strip_piece);
ZMK_EVENT_DECLARE(strip_ack);
ZMK_EVENT_IMPL(strip_piece);
ZMK_EVENT_IMPL(strip_ack);
ZMK_RELAY_EVENT_CENTRAL_TO_PERIPHERAL(strip_piece, sp8, );
ZMK_RELAY_EVENT_PERIPHERAL_TO_CENTRAL(strip_ack, sa8, );
ZMK_EVENT_IMPL(dial_query);
ZMK_EVENT_IMPL(view_state);
ZMK_RELAY_EVENT_CENTRAL_TO_PERIPHERAL(view_state, ds8, );
ZMK_RELAY_EVENT_PERIPHERAL_TO_CENTRAL(dial_query, dq8, );

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
ZMK_RELAY_EVENT_HANDLE(dial_query, dq8, );

#include <zmk/hid.h>
#include <zmk/hid_indicators.h>
ZMK_RELAY_EVENT_HANDLE(strip_ack, sa8, );
#include "strip_tx.h"
void view_clock(uint8_t out[6]);
unsigned dial_edit(unsigned layer);
static atomic_t force_send;
static void publish(struct k_work *work) {
    static struct view_state previous;
    struct dial_state now = dial_current();
    unsigned raw=zmk_hid_get_explicit_mods();
    struct view_state v={now.base,now.action,now.flags,now.layer,now.mac.ime,now.mac.profile,
        ((raw | (raw>>4))&15) | ((zmk_hid_indicators_get_current_profile()&2)<<3)};
    unsigned edit=dial_edit(now.layer);
    v.mods |= edit<<5; // 4 modifier bits + Caps Lock + 3 edit bits
    view_clock(v.time);
    if (!atomic_set(&force_send,0) && !memcmp(&previous,&v,sizeof(v))) return;
    atomic_set(&sadie_rgb_color, dial_color(now,edit));
    sync_fx(now,edit);
    previous = v;
    raise_view_state(v);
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
    if (as_dial_query(eh)->version == 8) {
#if IS_ENABLED(CONFIG_ZMK_RGB_UNDERGLOW)
        rgb_resync();
#endif
        music_changed(true);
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
#include "guide.h"
ZMK_RELAY_EVENT_HANDLE(strip_piece, sp8, );
#include "option_view.h"
ZMK_RELAY_EVENT_HANDLE(view_state, ds8, );

static struct k_spinlock mac_lock;
static struct music_strip song;
static struct sadie_time local_time;
static unsigned mods, ime;
static atomic_t snapshot = ATOMIC_INIT(-1);
static lv_color_t pixels[CANVAS_SIZE * CANVAS_SIZE];
static lv_obj_t *panel;
static void draw(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(slide_timer, draw);
static K_WORK_DELAYABLE_DEFINE(minute_timer, draw);
static K_WORK_DELAYABLE_DEFINE(scroll_timer, draw);

#include "music_screen.h"
static void draw(struct k_work *work) {
    k_spinlock_key_t key = k_spin_lock(&mac_lock);
    int value = atomic_get(&snapshot);
    unsigned keys=mods, input=ime;
    struct sadie_time sample=local_time;
    k_spin_unlock(&mac_lock, key);
    int flags = value < 0 ? -1 : (value >> 16) & 255;
    int layer = value < 0 ? -1 : value & 255;
    bool grid = flags >= 0 && (flags & INPUT_OPTION);
    if (!panel) {
        panel = lv_canvas_create(lv_scr_act());
        if (!panel) return;
        lv_canvas_set_buffer(panel, pixels, 68, 68, LV_IMG_CF_TRUE_COLOR);
        lv_obj_add_flag(panel,LV_OBJ_FLAG_HIDDEN);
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
    static lv_obj_t *screen;
    static lv_color_t buf[160*68];
    if (!screen) screen=lv_canvas_create(lv_layer_top());
    if (!screen) return;
    int stride=140;
    unsigned edit=value<0 ? 0 : (value>>8)&7;
    bool editing=edit==1 || edit==2;
    if (editing) {
        stride=160;
        draw_edit(panel,pixels,buf,edit);
    } else if (has_guide(layer)) {
        stride=160;
        guide(panel,pixels,buf,stride,true,layer,flags);
    } else if (grid) {
        stride=160;
        option_view(panel,pixels,buf,true,flags & INPUT_SHIFT);
    } else if ((layer==0 || layer==1) && draw_music(buf,sample)) {
        stride=160;
    } else {
        lv_canvas_fill_bg(panel,LVGL_BACKGROUND,LV_OPA_COVER);
        int clock_height=draw_base_clock(panel,sample,now);
        int status_height=stride-20-clock_height;
        blit_rows(buf,stride,0,pixels,clock_height);
        draw_status(panel,pixels,flags,keys,input,status_height);
        blit_rows(buf,stride,clock_height,pixels,status_height);
    }
    if (!grid && !editing) {
        lv_canvas_fill_bg(panel,LVGL_BACKGROUND,LV_OPA_COVER);
        draw_layer_title(panel,0,layer);
        blit_rows(buf,stride,stride-20,pixels,20);
    }
    lv_canvas_set_buffer(screen,buf,stride,68,LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(screen,LV_ALIGN_TOP_LEFT,0,0);
    lv_obj_invalidate(screen);
    if (sample.valid && !editing && !has_guide(layer) && !grid) {
        int64_t elapsed=sample.seconds*1000LL+now-sample.synced;
        k_work_reschedule_for_queue(zmk_display_work_q(),&minute_timer,K_MSEC(60000-elapsed%60000));
    }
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
    if (!zmk_split_bt_peripheral_is_connected() || (atomic_get(&attempts) && atomic_get(&snapshot)>=0)) return;
    raise_dial_query((struct dial_query){.version = 8});
    // GATT discovery and encryption can finish after the connection event.
    if (atomic_inc(&attempts) < 5) k_work_reschedule(&query_work, K_SECONDS(2));
}

static int connection(const zmk_event_t *eh) {
    atomic_set(&sadie_rgb_color, 0);
    atomic_set(&sadie_fx, 0);
    k_spinlock_key_t key=k_spin_lock(&mac_lock);
    song.token=song.used=0;
    mods=ime=0;
    atomic_set(&snapshot, -1);
    k_spin_unlock(&mac_lock,key);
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
    struct view_state v=*as_view_state(eh);
    struct dial_state s={v.base,v.action,v.flags,v.layer,{.ime=v.ime,.profile=v.profile}};
    uint8_t packet[7]={2};
    memcpy(packet+1,v.time,6);
    struct sadie_time t={0};
    set_time_packet(&t,packet,7,k_uptime_get());
    if (dial_valid(s) && zmk_split_bt_peripheral_is_connected()) {
        k_spinlock_key_t key = k_spin_lock(&mac_lock);
        unsigned edit=v.mods>>5;
        if (edit>4) edit=0;
        atomic_set(&sadie_rgb_color, dial_color(s,edit));
        sync_fx(s,edit);
        ime=v.ime;
        mods=v.mods&31;
        local_time=t;
        atomic_set(&snapshot, (s.flags << 16) | (edit<<8) | s.layer);
        k_spin_unlock(&mac_lock, key);
        redraw();
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(dial_receive, received);
ZMK_SUBSCRIPTION(dial_receive, view_state);

static int receive_piece(const zmk_event_t *eh) {
    if (!zmk_split_bt_peripheral_is_connected()) return ZMK_EV_EVENT_BUBBLE;
    const struct strip_piece *p=as_strip_piece(eh);
    k_spinlock_key_t key=k_spin_lock(&mac_lock);
    unsigned next=strip_receive(&song,p,k_uptime_get());
    bool done=music_ready(&song) || next==STRIP_STOP;
    k_spin_unlock(&mac_lock,key);
    if (done || !(next%(4*STRIP_STEP)) || next!=(p->address & STRIP_MASK)+STRIP_STEP)
        raise_strip_ack((struct strip_ack){(p->address & ~STRIP_MASK)|next});
    if (done || !(p->address & STRIP_MASK)) redraw();
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(strip_input,receive_piece);
ZMK_SUBSCRIPTION(strip_input,strip_piece);
#endif
