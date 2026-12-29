#pragma once

// Two overlapping passes add a single pixel of weight to selected labels.
static inline void draw_bold_label(lv_obj_t *canvas, int x, int y, int width,
                                   lv_draw_label_dsc_t *style, const char *text) {
    for (int offset = 0; offset <= 1; offset++)
        lv_canvas_draw_text(canvas, x + offset, y, width - 1, style, text);
}
