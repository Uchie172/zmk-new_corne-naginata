#include <assert.h>
#include "dial_state.h"

#define CONFIG_NICE_VIEW_WIDGET_STATUS 1
#define LVGL_FOREGROUND 1
typedef struct { unsigned char pixels[68][68]; } lv_img_dsc_t;
typedef lv_img_dsc_t lv_obj_t;
#define lv_canvas_get_img(canvas) (canvas)
static void lv_img_buf_set_px_color(lv_img_dsc_t *img, int x, int y, int color) {
    assert(x >= 0 && x < 68 && y >= 0 && y < 68);
    img->pixels[y][x] = color;
}
#include "option_grid.h"

int main(void) {
    for (int shift = 0; shift <= 1; shift++) {
        unsigned sh = shift ? INPUT_SHIFT : 0;
        for (int nag = 0; nag <= 1; nag++) {
            unsigned flags = nag ? INPUT_NAG : 0;
            unsigned grid = grid_flags(flags, nag, true, shift);
            assert(grid == (flags | INPUT_OPTION | sh));
            assert(dial_valid((struct dial_state){TRACK,TRACK,grid}));
            assert(grid_flags(flags,nag,false,shift) == flags);
            assert(grid_flags(flags,4,true,shift) == flags);
            assert(grid_flags(flags,2,true,shift) == (flags | INPUT_NUM | sh));
            flags |= INPUT_WIN;
            assert(grid_flags(flags,8+nag,true,shift) == flags);
        }
        for (int side = 0; side < 2; side++) {
            lv_obj_t canvas = {0};
            draw_option_grid(&canvas, side, shift);
            for (int i = 0; i < 15; i++) {
                int x = 4 + i%5*13, y = 6 + i/5*22;
                int ink = 0;
                for (int j = 0; j < 11; j++)
                    for (int k = 0; k < 9; k++) ink += canvas.pixels[y+j][x+k];
                assert(ink > 0);
                assert(canvas.pixels[y+13][x+2] == (!shift && (side ? i==1 || i==2 || i==10 : i==2)));
            }
        }
    }
}
