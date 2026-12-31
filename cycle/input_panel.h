#pragma once
#include "layer_badge.h"
#include "lock_badges.h"
#include "kanji.h"
// HID bit order: Control, Shift, Option/Alt, Command/Windows.
static bool mod_pixel(int x, int y, bool win, unsigned mods) {
    static const uint16_t mac[][13] = {
        {0,0,0,64,224,496,952,1820,3598,1548,0,0,0},
        {64,224,496,952,1820,3598,7967,7967,792,792,792,1016,1016},
        {0,0,7839,7839,768,384,192,96,48,24,31,31,0},
        {3598,6939,4370,8191,3854,272,272,272,3854,8191,4370,6939,3598},
    };
    static const uint8_t windows[][7] = {
        {14,17,16,16,16,17,14}, {15,16,16,14,1,1,30},
        {14,17,17,31,17,17,17}, {17,17,17,21,21,21,10},
    };
    int slot = x / 17, col = x % 17 - 2;
    if (!(mods & BIT(slot)) || col < 0 || col >= 13) return false;
    if (win) return col >= 1 && col < 11 && (windows[slot][y/2] & (16 >> ((col-1)/2)));
    return mac[slot][y] & (4096 >> col);
}

static int slide_offset;
// The lower canvas is scratch space until the grid or layer label is painted.
static void draw_layer_title(lv_obj_t *canvas, int y, int layer) {
    bool active = layer >= 0 && layer_inverted(layer);
    if (active) {
        lv_draw_rect_dsc_t ink;
        init_rect_dsc(&ink, LVGL_FOREGROUND);
        lv_canvas_draw_rect(canvas, 0, y, 68, 20, &ink);
    }
    lv_draw_label_dsc_t text;
    init_label_dsc(&text, active ? (LVGL_BACKGROUND) : (LVGL_FOREGROUND),
                   &lv_font_montserrat_14, LV_TEXT_ALIGN_CENTER);
    const char *title = layer >= 0 ? layer_badge(layer) :
        (zmk_split_bt_peripheral_is_connected() ? "SYNC" : "OFF");
    lv_canvas_draw_text(canvas, 0, y + (20 - lv_font_montserrat_14.line_height)/2, 68, &text, title);
    if (slide_offset) {
        lv_color_t *data = (lv_color_t *)lv_canvas_get_img(canvas)->data;
        for (int row = y; row < y+20; row++) {
            lv_color_t *line = data + row*68;
            for (int x = 67; x >= 0; x--)
                line[x] = x >= slide_offset ? line[x-slide_offset] : (LVGL_BACKGROUND);
        }
    }
}

static void draw_status(lv_obj_t *p,lv_color_t *src,int flags,unsigned mods,unsigned ime,int height) {
    lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
    if (flags<0) return;
    bool nag=flags & INPUT_NAG, win=flags & INPUT_WIN;
    bool paired=!win && ime;
    // Center IME and Naginata between the clock and the layer badge.
    // Keep Caps Lock above this line and the modifier icons below it.
    int middle=(height-17)/2;
    int caps_top=(middle-11)/2;
    int mods_top=middle+17+(height-middle-17-13)/2;
    for (int y=0;y<17;y++) {
        if (nag && y<16) for (int x=0;x<45;x++)
            if (kanji[7+x/15][x%15] & BIT(y))
                src[(y+middle)*68+(paired ? 1 : 11)+x]=LVGL_FOREGROUND;
        if (paired) for (int x=0;x<17;x++)
            if (ime_pixel(ime,x,y)) src[(y+middle)*68+(nag ? 49 : 26)+x]=LVGL_FOREGROUND;
    }
    for (int y=0;y<13;y++) for (int x=0;x<68;x++)
        if (mod_pixel(x,y,win,mods)) src[(y+mods_top)*68+x]=LVGL_FOREGROUND;
    if (mods & 16) for (int y=5;y<16;y++) for (int x=2;x<13;x++)
        if (lock_pixel(2,x,y)) src[(caps_top+y-5)*68+x+26]=LVGL_FOREGROUND;
}

static int draw_base_clock(lv_obj_t *p, struct sadie_time t, int64_t now) {
    char date[10]={0}, time[6]="--:--";
    lv_draw_label_dsc_t label;
    init_label_dsc(&label,LVGL_FOREGROUND,&lv_font_montserrat_14,LV_TEXT_ALIGN_CENTER);
    if (t.valid) {
        base_date_read(t,now,date);
        clock_read(t,now,time);
    }
    int y=4;
    if (date[0]) {
        lv_canvas_draw_text(p,0,y,68,&label,date);
    }
    y+=label.font->line_height+2;
    if (date[0]) {
        label.font=&lv_font_montserrat_12;
        lv_canvas_draw_text(p,0,y,68,&label,date+6);
    }
    y+=lv_font_montserrat_12.line_height+4;
    label.font=&lv_font_montserrat_16;
    lv_canvas_draw_text(p,0,y,68,&label,time);
    return y+label.font->line_height;
}

static void draw_date(lv_obj_t *p,struct sadie_time t,int64_t now,int y) {
    char date[10], time[6]="--:--";
    lv_draw_label_dsc_t label;
    init_label_dsc(&label,LVGL_FOREGROUND,&lv_font_montserrat_12,LV_TEXT_ALIGN_LEFT);
    if (t.valid) {
        date_read(t,now,date);
        clock_read(t,now,time);
        const char *days[]={"SUN","MON","TUE","WED","THU","FRI","SAT"};
        int day=0;
        while (day<6 && strcmp(date+6,days[day])) day++;
        date[5]='(';
        date[6]=0;
        int w=lv_txt_get_width(date,6,label.font,0,LV_TEXT_FLAG_NONE);
        int x=(68-w-20)/2;
        lv_canvas_draw_text(p,x,y,w+1,&label,date);
        lv_canvas_draw_text(p,x+w+15,y,6,&label,")");
        lv_color_t *src=(lv_color_t *)lv_canvas_get_img(p)->data;
        for (int i=0;i<15;i++) for (int j=0;j<16;j++)
            if (kanji[day][i]&BIT(j)) src[(y+j)*68+x+w+i]=LVGL_FOREGROUND;
    }
    label.font=&lv_font_montserrat_16;
    label.align=LV_TEXT_ALIGN_CENTER;
    lv_canvas_draw_text(p,0,y+20,68,&label,time);
}
