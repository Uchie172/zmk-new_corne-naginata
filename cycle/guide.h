#pragma once
#include "num_grid.h"
#include "guide_list.h"

// Logical rows run down a physically rotated canvas. Scratch tiles are 68px wide.
static void blit_rows(lv_color_t *dst, int stride, int y, const lv_color_t *src, int rows) {
    for (int x=0; x<68; x++)
        for (int i=0; i<rows; i++)
            dst[x*stride+stride-1-y-i] = src[i*68+x];
}

#include "settings_guide.h"
#include "edit_guide.h"

static bool has_guide(int layer) {
    return layer == 7 || layer == 2 || layer == 10 || layer == 14 || layer == 15 ||
           layer == 3 || layer == 11 || layer == 4 || layer == 12;
}

// Keep the dial and layer footers outside the list.
static void draw_list(lv_obj_t *p, lv_color_t *src, lv_color_t *dst, int stride,
                      const struct guide_row *rows) {
    int count=0;
    while (rows[count].key) count++;
    int height=stride==136 ? 136 : 140;
    bool media=rows==media_left || rows==vlc_left;
    bool browse=rows==browse_left || rows==win_browse_left;
    int header=media ? 15 : browse ? 18 : 0;
    int pitch=MIN(18,(height-header)/count);
    int top=header+(height-header-pitch*count)/2;
    lv_draw_label_dsc_t label;
    lv_draw_rect_dsc_t ink;
    init_rect_dsc(&ink,LVGL_FOREGROUND);
    init_label_dsc(&label,LVGL_BACKGROUND,&lv_font_unscii_8,LV_TEXT_ALIGN_CENTER);
    for (int i=0;i<68*stride;i++) dst[i]=LVGL_BACKGROUND;
    if (header) {
        lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
        lv_draw_label_dsc_t title;
        init_label_dsc(&title,LVGL_FOREGROUND,&lv_font_montserrat_12,LV_TEXT_ALIGN_CENTER);
        lv_canvas_draw_text(p,0,0,68,&title,rows==vlc_left ? "VLC" : media ? "INFUSE" : "BROWSE");
        lv_canvas_draw_rect(p,1,header-1,66,1,&ink);
        blit_rows(dst,stride,0,src,header);
    }
    for (int i=0;i<count;i++) {
        lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
        int y=media ? 1 : (pitch-10)/2;
        if (media && (i==2 || i==5 || i==8))
            lv_canvas_draw_rect(p,12,0,55,1,&ink);
        if ((browse && (i==4 || i==7)) ||
            ((rows==mac_nav_left || rows==win_nav_left) && (i==4 || i==6 || i==8)))
            lv_canvas_draw_rect(p,1,0,66,1,&ink);
        if (rows[i].key==' ') {
            lv_canvas_draw_rect(p,1,0,66,1,&ink);
        } else {
            char key[]={rows[i].key,0};
            lv_canvas_draw_rect(p,0,y,10,10,&ink);
            lv_canvas_draw_text(p,0,y+1,10,&label,key);
        }
        int x=12;
        for (const char *c=rows[i].action;*c;c++) {
            int w=guide_width(*c);
            for (int col=0;col<w-1 && x+col<68;col++)
                for (int row=0;row<7;row++)
                    if (guide_dot(*c,col,row)) src[(y+1+row)*68+x+col]=LVGL_FOREGROUND;
            x+=w;
        }
        blit_rows(dst,stride,top+i*pitch,src,pitch);
    }
}

static void guide(lv_obj_t *p, lv_color_t *src, lv_color_t *dst, int stride,
                  bool right, int layer, unsigned flags) {
    if (layer==7) {
        int active=-1;
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
        active=zmk_ble_active_profile_index();
#endif
        settings_guide(p,src,dst,stride,right,active);
        return;
    }
    const struct guide_row *rows=guide_list(layer,right);
    if (rows) {
        draw_list(p,src,dst,stride,rows);
        return;
    }
    lv_draw_label_dsc_t key,action;
    init_label_dsc(&key,LVGL_BACKGROUND,&lv_font_unscii_8,LV_TEXT_ALIGN_CENTER);
    init_label_dsc(&action,LVGL_FOREGROUND,&lv_font_unscii_8,LV_TEXT_ALIGN_CENTER);
    lv_draw_rect_dsc_t ink;
    init_rect_dsc(&ink,LVGL_FOREGROUND);
    for (int i=0;i<stride*68;i++) dst[i]=LVGL_BACKGROUND;

    if (layer==3) {
        // Mac FN: 6 physical columns, 3 rows, then the dial hint at y=112.
        static const uint16_t icons[6][9]={
            {511,257,381,257,377,257,263,266,508}, // Quick Note
            {16,130,56,68,325,68,56,130,16},       // dim
            {16,130,56,124,381,124,56,130,16},     // bright
            {0},                                  // C is unassigned
            {56,68,68,324,324,186,16,16,56},       // microphone
            {60,96,192,384,384,387,198,124,56},    // moon
        };
        for (int r=0;r<3;r++) {
            lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
            for (int c=0;c<6;c++) {
                int x=1+11*c, i=r*6+c;
                char name[]={"OQWERTCASDFGSZXCVB"[i],0};
                lv_canvas_draw_rect(p,x,0,10,11,&ink);
                lv_canvas_draw_text(p,x,1,10,&key,name);
                if (c<5) lv_canvas_draw_rect(p,x+10,11,1,26,&ink);
                if (r<2) {
                    // Stack F over the number so 10–12 fit without clipping.
                    int n=i+1;
                    lv_canvas_draw_text(p,x,13,10,&action,"F");
                    for (int d=0;d<(n>=10 ? 2 : 1);d++) {
                        char digit='0'+(n>=10 && !d ? 1 : n%10);
                        int dx=x+(n>=10 ? 1+4*d : 3);
                        for (int y=0;y<7;y++) for (int j=0;j<3;j++)
                            if (guide_dot(digit,j,y)) src[(23+y)*68+dx+j]=LVGL_FOREGROUND;
                    }
                } else {
                    for (int y=0;y<9;y++) for (int j=0;j<9;j++)
                        if (icons[c][y]&BIT(8-j)) src[(17+y)*68+x+j]=LVGL_FOREGROUND;
                    if (c==1 || c==2) lv_canvas_draw_text(p,x,27,10,&action,c==1?"-":"+");
                }
            }
            blit_rows(dst,stride,37*r,src,37);
        }
    } else if (layer==11) {
        // Each physical row becomes a column of six key / function pairs.
        action.letter_space=-1;
        for (int row=0;row<6;row++) {
            lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
            for (int col=0;col<2;col++) {
                int i=6*col+row, x=34*col;
                char name[]={"OQWERTCASDFG"[i],0}, function[4];
                snprintk(function,sizeof(function),"F%d",i+1);
                lv_canvas_draw_rect(p,x+1,3,11,12,&ink);
                lv_canvas_draw_text(p,x+1,5,11,&key,name);
                lv_canvas_draw_text(p,x+12,5,22,&action,function);
            }
            blit_rows(dst,stride,2+row*18,src,18);
        }
    }
    if (layer==3 || layer==11) {
        lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
        lv_canvas_draw_rect(p,1,0,66,1,&ink);
        action.letter_space=-1;
        lv_canvas_draw_text(p,0,8,68,&action,"Push Menu");
        blit_rows(dst,stride,112,src,24);
        return;
    }

    bool shift=flags & INPUT_SHIFT;
    // Leave room for the right layer badge or left dial hint.
    int pitch=right ? 37 : 29;
    for (int r=0;r<3;r++) {
        lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
        for (int c=0;c<5;c++) {
            int x=2+13*c, y=11+(pitch-11-8)/2;
            char value[]={num_row(right,shift,r)[c],0};
            if (c<4) lv_canvas_draw_rect(p,x+12,11,1,pitch-11,&ink);
            char name[]={num_key(right,r,c),0};
            lv_canvas_draw_rect(p,x,0,12,11,&ink);
            lv_canvas_draw_text(p,x,1,12,&key,name);
            if (value[0]==' ') continue;
            if (right && !shift && r==2 && c==4) {
                static const uint16_t backspace[]={63,65,149,265,149,65,63};
                for (int i=0;i<7;i++) for (int j=0;j<9;j++)
                    if (backspace[i]&BIT(8-j)) src[(y+i)*68+x+1+j]=LVGL_FOREGROUND;
            } else if (!right && (flags & INPUT_NAG) && c==0 && r!=1) {
                for (int k=0;k<=(r==2);k++) {
                    lv_canvas_draw_rect(p,x+2+2*k,y+2*k,8-2*k,1,&ink);
                    lv_canvas_draw_rect(p,x+2+2*k,y+2*k,1,8-2*k,&ink);
                }
            } else {
                lv_canvas_draw_text(p,x,y,12,&action,value);
            }
        }
        blit_rows(dst,stride,r*pitch,src,pitch);
    }
    lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
    lv_canvas_draw_rect(p,1,0,66,1,&ink);
    action.letter_space=-1;
    if (right) {
        const char *thumb=num_row(true,shift,3);
        for (int i=0;i<3;i++) {
            char value[]={thumb[i],0};
            lv_canvas_draw_text(p,1+22*i,10,22,&action,i ? value : "Ent");
            if (i<2) lv_canvas_draw_rect(p,22+22*i,0,1,28,&ink);
        }
        blit_rows(dst,stride,3*pitch,src,29);
    } else {
        // Three thumb positions. Invert the middle key while Shift is held.
        static const uint16_t arrow[13]={64,224,496,952,1820,3598,7967,7967,792,792,792,1016,1016};
        lv_canvas_draw_rect(p,22,1,1,24,&ink);
        lv_canvas_draw_rect(p,44,1,1,24,&ink);
        if (shift) lv_canvas_draw_rect(p,23,1,21,24,&ink);
        for (int y=0;y<13;y++) for (int x=0;x<13;x++)
            if (arrow[y]&BIT(12-x))
                src[(6+y)*68+27+x]=shift ? (LVGL_BACKGROUND) : (LVGL_FOREGROUND);
        lv_canvas_draw_rect(p,1,25,66,1,&ink);
        lv_canvas_draw_text(p,0,32,68,&action,(flags & INPUT_WIN) ? "Push C0" : "Push G0");
        blit_rows(dst,stride,3*pitch,src,49);
    }
}
