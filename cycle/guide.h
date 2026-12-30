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
    bool num=flags & INPUT_NUM, shift=flags & INPUT_SHIFT;
    const char *keys=right ? "YUIOP'HJKL;-NM,.=/" : "OQWERTCASDFGSZXCVB";
    lv_draw_label_dsc_t key,action;
    init_label_dsc(&key,LVGL_BACKGROUND,&lv_font_unscii_8,LV_TEXT_ALIGN_CENTER);
    init_label_dsc(&action,LVGL_FOREGROUND,&lv_font_unscii_8,LV_TEXT_ALIGN_CENTER);
    lv_draw_rect_dsc_t ink;
    init_rect_dsc(&ink,LVGL_FOREGROUND);
    // The right display reserves 20px for its layer badge below the hint.
    int height=num ? 112 : stride-24, pitch=num ? 29 : 54, count=num ? 3 : 2;
    for (int i=0;i<stride*68;i++) dst[i]=LVGL_BACKGROUND;
    for (int r=0;r<count;r++) {
        lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
        lv_canvas_draw_rect(p,1,0,66,11,&ink);
        for (int c=0;c<6;c++) {
            int x=1+11*c, index=6*r+c;
            char name[]={keys[index],0};
            lv_canvas_draw_text(p,x,1,10,&key,name);
            if (c<5) lv_canvas_draw_rect(p,x+10,11,1,pitch-11,&ink);
            if (!num) {
                char number[3];
                snprintk(number,sizeof(number),"%d",index+1);
                lv_canvas_draw_text(p,x,18,10,&action,"F");
                int start=x+(index<9 ? 3 : 1);
                for (int j=0;number[j];j++)
                    for (int y=0;y<7;y++) for (int col=0;col<3;col++)
                        if (guide_dot(number[j],col,y))
                            src[(29+2*y)*68+start+4*j+col]=src[(30+2*y)*68+start+4*j+col]=LVGL_FOREGROUND;
            } else if (!right && !index) {
                // Escape: diagonal arrow pointing out of the cell.
                lv_canvas_draw_rect(p,x+1,15,7,1,&ink);
                lv_canvas_draw_rect(p,x+1,15,1,7,&ink);
                for (int j=1;j<8;j++) src[(15+j)*68+x+1+j]=LVGL_FOREGROUND;
            } else if (right && index==16) {
                static const uint16_t backspace[]={63,65,149,265,149,65,63};
                for (int y=0;y<7;y++) for (int j=0;j<9;j++)
                    if (backspace[y]&BIT(8-j)) src[(16+y)*68+x+j]=LVGL_FOREGROUND;
            } else if (!right && (flags & INPUT_NAG) && (index==1 || index==13)) {
                for (int k=0;k<=(index==13);k++) {
                    lv_canvas_draw_rect(p,x+1+2*k,15+2*k,8-2*k,1,&ink);
                    lv_canvas_draw_rect(p,x+1+2*k,15+2*k,1,8-2*k,&ink);
                }
            } else {
                char value[]={num_row(right,shift,r)[c],0};
                lv_canvas_draw_text(p,x,15,10,&action,value);
            }
        }
        blit_rows(dst,stride,r*pitch,src,pitch);
    }
    lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
    int rest=height-count*pitch;
    lv_canvas_draw_rect(p,1,0,66,1,&ink);
    if (num) {
        const char *thumb=right ? num_row(true,shift,3) : " S ";
        for (int i=0;i<3;i++) {
            char value[]={thumb[i],0};
            action.letter_space=-1;
            const char *text=right && !i ? "Ent" : !right && i==1 ? "Sft" : value;
            lv_canvas_draw_text(p,1+22*i,7,22,&action,text);
            if (i<2) lv_canvas_draw_rect(p,22+22*i,0,1,rest,&ink);
        }
    }
    lv_canvas_draw_rect(p,1,rest,66,1,&ink);
    action.letter_space=-1;
    const char *aux=!num ? "Push Menu" : right ? (shift ? "SHIFT" : "C+Dir CP") :
                    (flags & INPUT_WIN) ? "Push C0" : "Push G0";
    lv_canvas_draw_text(p,0,rest+7,68,&action,aux);
    blit_rows(dst,stride,count*pitch,src,rest+24);
}
