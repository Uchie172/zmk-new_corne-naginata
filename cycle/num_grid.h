#pragma once
#include <stdbool.h>

// US key legends. Pair macros use their opening symbol.
static inline const char *num_row(bool right, bool shift, int row) {
    static const char *const left_keys[2][3] = {
        {" [];'~", " ():\"&", " {}|\\`"},
        {" {}:\"~", " ():\"&", " {}||~"},
    };
    static const char *const right_keys[2][4] = {
        {"/789*%", "-456+\\", "=123<$", "E0."},
        {"/&*(*%", "-$%^+|", "+!@#<$", "E)>"},
    };
    return right ? right_keys[shift][row] : left_keys[shift][row];
}

#ifdef CONFIG_NICE_VIEW_WIDGET_STATUS
static inline void draw_num_grid(lv_obj_t *canvas, bool right, bool shift, bool nag) {
    lv_draw_label_dsc_t key;
    lv_draw_rect_dsc_t ink;
    init_rect_dsc(&ink, LVGL_FOREGROUND);
    init_label_dsc(&key, LVGL_FOREGROUND, &lv_font_unscii_8, LV_TEXT_ALIGN_CENTER);
    int height = right ? 16 : 14;
    int top = right ? 2 : 26;
    int count = right ? 4 : 3;
    for (int r = 0; r < count; r++) {
        const char *row = num_row(right, shift, r);
        int y = top + height * r;
        int n = r == 3 ? 3 : 6;
        for (int c = 0; c < n; c++) {
            int x = 2 + 11*c;
            int t = y + (height - 8)/2;
            char text[] = {row[c], 0};
            if (!right && c == 0 && r == 0) {
                // Escape
                lv_canvas_draw_rect(canvas, x+1, t+1, 7, 1, &ink);
                lv_canvas_draw_rect(canvas, x+1, t+1, 1, 6, &ink);
                for (int i = 1; i <= 5; i++)
                    lv_canvas_draw_rect(canvas, x+1+i, t+1+i, 2, 1, &ink);
            } else if (!right && nag && c == 1 && r != 1) {
                // Japanese opening brackets, single or double.
                for (int i = 0; i <= (r == 2); i++) {
                    lv_canvas_draw_rect(canvas, x+1+2*i, t+2*i, 7-2*i, 1, &ink);
                    lv_canvas_draw_rect(canvas, x+1+2*i, t+2*i, 1, 8-2*i, &ink);
                }
            } else {
                lv_canvas_draw_text(canvas, x, t, 9, &key, text);
            }
            if (c + 1 < n) lv_canvas_draw_rect(canvas, x+10, y, 1, height-1, &ink);
        }
        if (r + 1 < count) lv_canvas_draw_rect(canvas, 2, y+height-1, 64, 1, &ink);
    }
}
#endif
