#pragma once
// The display queue reuses the dial canvas for horizontal text before rendering
// the normal content underneath a separate, physically rotated full-screen canvas.
#if IS_ENABLED(CONFIG_ZMK_RGB_UNDERGLOW)
static bool draw_rgb_notice(void);
#endif
static int64_t volume_until;
static void volume_expired(struct k_work *work) { refresh(); }
static K_WORK_DELAYABLE_DEFINE(volume_timer, volume_expired);

static void volume_turn(void) {
    if (!zmk_display_is_initialized()) return;
    k_spinlock_key_t key = k_spin_lock(&lock);
    volume_until = k_uptime_get() + VOLUME_DURATION;
    k_spin_unlock(&lock, key);
    refresh();
}

static bool draw_overlay(bool show_guide,struct dial_state current) {
    static lv_obj_t *overlay;
    static lv_color_t buf[160*68];
    k_spinlock_key_t key = k_spin_lock(&lock);
    int64_t remaining = volume_until - k_uptime_get();
    k_spin_unlock(&lock, key);
    unsigned edit=dial_edit(current.layer);
    bool editing=edit==3 || edit==4;
    if (!editing && remaining <= 0 && !show_guide) {
        if (overlay) lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);
        return false;
    }
    if (remaining > 0) k_work_reschedule_for_queue(zmk_display_work_q(), &volume_timer, K_MSEC(remaining));
    if (!overlay) {
        overlay = lv_canvas_create(lv_layer_top());
        if (!overlay) return false;
    }
    bool option=current.flags & INPUT_OPTION;
    int stride=(editing || remaining>0 || option) ? 160 : 136;
    lv_canvas_set_buffer(overlay,buf,stride,68,LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(overlay,LV_ALIGN_TOP_LEFT,160-stride,0);
    if (editing) {
        draw_edit(panel,pixels,buf,edit);
        lv_obj_clear_flag(overlay,LV_OBJ_FLAG_HIDDEN);
        lv_obj_invalidate(overlay);
        return true;
    }
    if (remaining<=0) {
        if (option) option_view(panel,pixels,buf,false,current.flags & INPUT_SHIFT);
        else guide(panel,pixels,buf,stride,false,current.layer,current.flags);
#if IS_ENABLED(CONFIG_ZMK_RGB_UNDERGLOW)
        if (current.layer==7 && draw_rgb_notice()) {
            blit_rows(buf,stride,68,pixels,68);
        }
#endif
        lv_obj_clear_flag(overlay,LV_OBJ_FLAG_HIDDEN);
        lv_obj_invalidate(overlay);
        return true;
    }
    unsigned value = atomic_get(&volume_level);
    char number[8];
    if (value <= 100) snprintk(number, sizeof(number), "%u%%", value);
    else snprintk(number, sizeof(number), "%s", value == AUDIO_MUTED ? "MUTE" : "--");
    lv_canvas_fill_bg(panel, LVGL_BACKGROUND, LV_OPA_COVER);
    lv_draw_label_dsc_t label;
    init_label_dsc(&label, LVGL_FOREGROUND, &lv_font_montserrat_14, LV_TEXT_ALIGN_CENTER);
    lv_canvas_draw_text(panel, 0, 0, 68, &label, "VOLUME");
    label.font = &lv_font_montserrat_18;
    lv_canvas_draw_text(panel, 0, 24, 68, &label, number);
    for (int y = 0; y < 160; y++) {
        for (int x = 0; x < 68; x++) {
            lv_color_t color = LVGL_BACKGROUND;
            if (y >= 7 && y < 26) color = pixels[(y-7)*68+x];
            else if (y >= 128 && y < 155) color = pixels[(y-128+24)*68+x];
            else if (volume_pixel(value,x,y)) color = LVGL_FOREGROUND;
            buf[x*160+159-y] = color;
        }
    }
    lv_obj_clear_flag(overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_invalidate(overlay);
    return false;
}
