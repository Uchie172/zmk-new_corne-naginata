#pragma once
#include "option_grid.h"

// Three 46px rows plus a 22px modifier legend. Reuse the 68px scratch canvas.
static void option_view(lv_obj_t *p, lv_color_t *src, lv_color_t *dst, bool right, bool shift) {
    const char *keys=right ? "YUIOPHJKL;NM,./" : "QWERTASDFGZXCVB";
    lv_draw_rect_dsc_t ink;
    lv_draw_label_dsc_t label;
    init_rect_dsc(&ink,LVGL_FOREGROUND);
    init_label_dsc(&label,LVGL_BACKGROUND,&lv_font_unscii_8,LV_TEXT_ALIGN_CENTER);
    for (int r=0; r<3; r++) {
        lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
        lv_canvas_draw_rect(p,2,0,65,12,&ink);
        for (int c=0; c<5; c++) {
            char key[]={keys[5*r+c],0};
            lv_canvas_draw_text(p,2+13*c,2,12,&label,key);
        }
        option_symbols(p,right,shift,r);
        blit_rows(dst,160,46*r,src,46);
    }
    lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
    lv_canvas_draw_rect(p,2,0,65,1,&ink);
    init_label_dsc(&label,LVGL_FOREGROUND,&lv_font_unscii_8,LV_TEXT_ALIGN_CENTER);
    lv_canvas_draw_text(p,0,7,68,&label,shift ? "OPT+SFT" : "OPT");
    blit_rows(dst,160,138,src,22);
}
