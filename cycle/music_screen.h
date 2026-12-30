#pragma once
// The right half scrolls locally. Only copy the two visible windows under the lock.
static bool draw_music(lv_color_t *buf, struct sadie_time sample) {
    uint16_t lines[2][64] = {0};
    int64_t now = k_uptime_get();
    k_spinlock_key_t key = k_spin_lock(&mac_lock);
    if (!music_ready(&song) || !sample.valid) {
        k_spin_unlock(&mac_lock,key);
        return false;
    }
    bool scroll = song.width[0] > 64 || song.width[1] > 64;
    for (int i=0; i<2; i++) {
        int start = music_offset(song.width[i], MAX(0, now-song.started));
        for (int x=0; x<64; x++) {
            int col = start+x;
            if (col < 0 || col >= (int)song.width[i]) continue;
            unsigned j = 2*(col + (i ? song.width[0] : 0));
            lines[i][x] = song.columns[j] | (song.columns[j+1]<<8);
        }
    }
    k_spin_unlock(&mac_lock,key);
    lv_canvas_fill_bg(panel,LVGL_BACKGROUND,LV_OPA_COVER);
    draw_date(panel,sample,now,0);
    lv_draw_label_dsc_t text;
    init_label_dsc(&text, LVGL_FOREGROUND, &lv_font_montserrat_12, LV_TEXT_ALIGN_CENTER);
    lv_canvas_draw_text(panel,0,46,68,&text,"MUSIC");
    for (int x=0; x<68; x++) {
        for (int y=0; y<160; y++) {
            lv_color_t color = LVGL_BACKGROUND;
            if (y>=4 && y<45) color = pixels[(y-4)*68+x];
            else if (y>=76 && y<92) color = pixels[(y-76+46)*68+x];
            else if (y==49 && x>=6 && x<62) color = LVGL_FOREGROUND;
            else if (y>=58 && y<77 && x>=27 && x<43 &&
                     ((x>=30 && x<33 && y<74) || (x>=40 && y<72) ||
                      (x>=30 && y<62) || (x<=32 && y>=72) ||
                      (x>=37 && y>=70 && y<75))) color = LVGL_FOREGROUND;
            else if (x>=2 && x<66 && y>=96) {
                int row = y>=118, dy = y-(row ? 118 : 96);
                if (dy<16 && (lines[row][x-2] & (1u<<dy))) color = LVGL_FOREGROUND;
            }
            buf[x*160+159-y] = color;
        }
    }
    if (scroll) k_work_reschedule_for_queue(zmk_display_work_q(),&scroll_timer,K_MSEC(MUSIC_FRAME_MS));
    return true;
}
