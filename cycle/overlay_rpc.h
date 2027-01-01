#pragma once
// Read-only Studio subscription. Never transmit pressed positions or typed text.
// v1: version, layer, flags, dial, profile, dial base (bits 0-4) + edit mode (bits 5-7), 48 little-endian bindings.
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/iterable_sections.h>
static struct zmk_rpc_custom_subsystem_meta overlay_meta = {
    .security = ZMK_STUDIO_RPC_HANDLER_SECURED,
};
ZMK_RPC_CUSTOM_SUBSYSTEM(sadie_overlay, &overlay_meta, overlay_subscribe);
static atomic_t overlay_lease, overlay_epoch;
static K_SEM_DEFINE(overlay_wake,0,1);
static uint8_t overlay_reply[6+48*4];

static uint32_t overlay_id(const struct zmk_behavior_binding *b) {
    if (!b || !b->behavior_dev) return 0;
    if (!strcmp(b->behavior_dev,DEVICE_DT_NAME(DT_NODELABEL(kp)))) return b->param1;
    // Reserve bit 23 for a non-keypress behavior and its two parameters.
    uint32_t hash = 2166136261U;
    for (const unsigned char *p=(const unsigned char *)b->behavior_dev; *p; p++)
        hash=(hash ^ *p)*16777619U;
    hash=(hash ^ b->param1)*16777619U;
    return ((hash ^ b->param2)*16777619U) | 0x800000U;
}
static void overlay_snapshot(uint8_t *out) {
    struct dial_state s=dial_current();
    out[0]=1; out[1]=s.layer; out[2]=(s.flags & ~INPUT_MOD) | (atomic_get(&overlay_peek) ? 0x40 : 0);
    out[3]=s.action; out[4]=zmk_ble_active_profile_index(); out[5]=s.base | (dial_edit(s.layer)<<5);
    for (int i=0;i<48;i++) {
        const struct zmk_behavior_binding *b=zmk_keymap_get_layer_binding_at_idx(s.layer,i);
        if ((s.layer==14 || s.layer==15) && b && b->behavior_dev &&
            !strcmp(b->behavior_dev,DEVICE_DT_NAME(DT_NODELABEL(trans))))
            b=zmk_keymap_get_layer_binding_at_idx(s.layer==14 ? 2 : 10,i);
        sys_put_le32(overlay_id(b),out+6+i*4);
    }
}
static bool overlay_encode(pb_ostream_t *stream,const pb_field_t *field,void *const *arg) {
    return pb_encode_tag_for_field(stream,field) &&
        pb_encode_string(stream,*arg,sizeof(overlay_reply));
}
static bool overlay_subscribe(const zmk_custom_CallRequest *req,pb_callback_t *res) {
    if (req->payload.size!=1 || req->payload.bytes[0]!=1) return false;
    overlay_snapshot(overlay_reply);
    res->arg=overlay_reply;
    res->funcs.encode=overlay_encode;
    atomic_inc(&overlay_epoch);
    atomic_set(&overlay_lease,k_uptime_get()/1000+75);
    return true;
}
static void overlay_changed(void) {
    if (atomic_get(&overlay_lease)) k_sem_give(&overlay_wake);
}
// Studio may wait for transport space. Keep this off the HID and display queues.
static void overlay_worker(void *a,void *b,void *c) {
    static uint8_t data[sizeof(overlay_reply)];
    static uint8_t last[sizeof(overlay_reply)];
    atomic_val_t epoch=0;
    while (true) {
        k_sem_take(&overlay_wake,K_FOREVER);
        k_msleep(12);
        if (atomic_get(&overlay_lease) <= k_uptime_get()/1000) continue;
        atomic_val_t current=atomic_get(&overlay_epoch);
        overlay_snapshot(data);
        if (epoch==current && memcmp(last,data,sizeof(data))==0) continue;
        epoch=current;
        memcpy(last,data,sizeof(data));
        uint8_t index=0;
        STRUCT_SECTION_FOREACH(zmk_rpc_custom_subsystem,sub) {
            if (sub==&zmk_rpc_custom_subsystem_sadie_overlay) {
                raise_zmk_studio_custom_notification((struct zmk_studio_custom_notification){
                    .subsystem_index=index, .encode_payload={.funcs.encode=overlay_encode,.arg=data}});
                break;
            }
            index++;
        }
    }
}
K_THREAD_DEFINE(sadie_overlay_worker,3072,overlay_worker,NULL,NULL,NULL,10,0,0);
