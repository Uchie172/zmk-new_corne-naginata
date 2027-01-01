#pragma once
#include "edit_data.h"

// Each five-key group follows the physical row, including the two punctuation keys.
static void draw_edit(lv_obj_t *p, lv_color_t *src, lv_color_t *dst, unsigned edit) {
    static const char *const labels[4][15]=NG_EDIT_ROWS;
    static const char *const titles[]={"EDIT DF","EDIT CV","EDIT JK","EDIT M,"};
    const char *keys=edit<=2 ? "YUIOPHJKL-NM,./" : "QWERTASDFGZXCVB";
    lv_draw_label_dsc_t text;
    lv_draw_rect_dsc_t ink;
    init_rect_dsc(&ink,LVGL_FOREGROUND);
    init_label_dsc(&text,LVGL_FOREGROUND,&lv_font_unscii_8,LV_TEXT_ALIGN_CENTER);
    lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
    lv_canvas_draw_text(p,0,0,68,&text,titles[edit-1]);
    blit_rows(dst,160,0,src,10);
    if (edit==3 && NG_JK_GRID) {
        // Hand drawn symbols fit in 11 columns without a CJK font.
        static const uint16_t glyph[15][9]=NG_JK_GLYPHS;
        for (int r=0;r<3;r++) {
            lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
            lv_canvas_draw_rect(p,0,0,68,1,&ink);
            for (int c=0;c<5;c++) {
                int x=c*68/5,i=r*5+c;
                if (c) lv_canvas_draw_rect(p,x,0,1,50,&ink);
                char k[]={keys[i],0};
                lv_canvas_draw_text(p,x+1,6,12,&text,k);
                for (int y=0;y<9;y++) for (int j=0;j<11;j++)
                    if (glyph[i][y] & (1u<<(10-j)))
                        lv_canvas_draw_rect(p,x+2+j,22+2*y,1,2,&ink);
            }
            blit_rows(dst,160,10+r*50,src,50);
        }
        return;
    }
    text.color=LVGL_BACKGROUND;
    for (int i=0;i<15;i++) {
        lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
        lv_canvas_draw_rect(p,0,0,10,10,&ink);
        char k[]={keys[i],0};
        lv_canvas_draw_text(p,0,1,10,&text,k);
        if (i%5==0) lv_canvas_draw_rect(p,10,0,58,1,&ink);
        int x=13;
        for (const char *s=labels[edit-1][i];*s;s++) {
            int w=guide_width(*s);
            for (int a=0;a<w-1 && x+a<68;a++) for (int b=0;b<7;b++)
                if (guide_dot(*s,a,b)) src[(b+2)*68+x+a]=LVGL_FOREGROUND;
            x+=w;
        }
        blit_rows(dst,160,10+10*i,src,10);
    }
}
