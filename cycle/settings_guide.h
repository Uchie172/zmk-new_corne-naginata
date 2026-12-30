#pragma once

// Text in these rows uses the same compact font as NAV and FN.
static void settings_text(lv_color_t *src, int x, int y, const char *s) {
    for (; *s; s++) {
        int w=guide_width(*s);
        for (int i=0;i<w-1 && x+i<68;i++)
            for (int j=0;j<7;j++)
                if (guide_dot(*s,i,j)) src[(y+j)*68+x+i]=LVGL_FOREGROUND;
        x+=w;
    }
}

static void settings_guide(lv_obj_t *p,lv_color_t *src,lv_color_t *dst,int stride,
                           bool right,int active) {
    lv_draw_rect_dsc_t ink;
    lv_draw_label_dsc_t normal,reverse,title;
    init_rect_dsc(&ink,LVGL_FOREGROUND);
    init_label_dsc(&normal,LVGL_FOREGROUND,&lv_font_unscii_8,LV_TEXT_ALIGN_CENTER);
    init_label_dsc(&reverse,LVGL_BACKGROUND,&lv_font_unscii_8,LV_TEXT_ALIGN_CENTER);
    init_label_dsc(&title,LVGL_FOREGROUND,&lv_font_montserrat_12,LV_TEXT_ALIGN_CENTER);
    lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
    if (!right) {
        for (int row=0;row<2;row++) {
            int y=row*34;
            settings_text(src,row ? 14 : 17,y+1,row ? "DISCONNECT" : "BT SELECT");
            for (int col=0;col<5;col++) {
                int x=2+13*col;
                char key[]={"QWERTASDFG"[row*5+col],0};
                char num[]={'1'+col,0};
                bool selected=active==col;
                if (selected) lv_canvas_draw_rect(p,x,y+10,12,21,&ink);
                lv_canvas_draw_text(p,x,y+12,12,selected ? &reverse : &normal,key);
                lv_canvas_draw_text(p,x,y+22,12,selected ? &reverse : &normal,num);
            }
            lv_canvas_draw_rect(p,1,y+33,66,1,&ink);
        }
        blit_rows(dst,stride,0,src,68);
        lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
        const char *keys[]={"Z","Cmd","Spc","Opt"};
        const char *actions[]={"Clear BT","Prev BT","Next BT","Mac BLE"};
        for (int i=0;i<4;i++) {
            int y=4+i*16;
            lv_canvas_draw_rect(p,1,y,18,11,&ink);
            if (!i) lv_canvas_draw_text(p,2,y+1,16,&reverse,keys[i]);
            if (i) {
                // White compact legends for the wider thumb and modifier names.
                for (int k=0;k<3;k++) for (int dx=0;dx<3;dx++) for (int dy=0;dy<7;dy++)
                    if (guide_dot(keys[i][k],dx,dy)) src[(y+2+dy)*68+4+4*k+dx]=LVGL_BACKGROUND;
            }
            settings_text(src,24,y+2,actions[i]);
        }
        blit_rows(dst,stride,68,src,68);
        return;
    }

    lv_canvas_draw_text(p,0,0,68,&title,"RGB");
    const char *fx[]={"On/Off","Next FX","Prev FX"};
    for (int i=0;i<3;i++) {
        char key[]={"YUI"[i],0};
        int y=17+12*i;
        lv_canvas_draw_rect(p,3,y,11,10,&ink);
        lv_canvas_draw_text(p,3,y+1,11,&reverse,key);
        settings_text(src,20,y+1,fx[i]);
    }
    lv_canvas_draw_rect(p,1,53,66,1,&ink);
    lv_canvas_draw_text(p,32,56,16,&normal,"+");
    lv_canvas_draw_text(p,50,56,16,&normal,"-");
    blit_rows(dst,stride,0,src,66);
    lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
    const char *values[]={"Hue","Sat","Bright","Speed"};
    for (int i=0;i<4;i++) {
        int y=i*11;
        settings_text(src,2,y+1,values[i]);
        char up[]={"HJKL"[i],0}, down[]={"NM,."[i],0};
        lv_canvas_draw_text(p,32,y+1,16,&normal,up);
        lv_canvas_draw_text(p,50,y+1,16,&normal,down);
    }
    lv_canvas_draw_rect(p,1,45,66,1,&ink);
    blit_rows(dst,stride,66,src,46);
    lv_canvas_fill_bg(p,LVGL_BACKGROUND,LV_OPA_COVER);
    normal.letter_space=-1;
    for (int i=0;i<3;i++) {
        int x=1+22*i;
        lv_canvas_draw_text(p,x,4,22,&normal,i==2 ? "Win" : "Mac");
        lv_canvas_draw_text(p,x,16,22,&normal,i==1 ? "BLE" : "USB");
        if (i<2) lv_canvas_draw_rect(p,x+21,1,1,26,&ink);
    }
    blit_rows(dst,stride,112,src,28);
}
