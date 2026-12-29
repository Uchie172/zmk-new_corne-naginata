#include <assert.h>
#include "cursor.h"
#include "tile_preview.h"

int main(void) {
    const enum layout layouts[][4] = {{HALVES, STACKED, LEFT_BIG, RIGHT_BIG},
                                      {HALVES, LEFT_BIG, QUADS}};
    for (int win = 0; win <= 1; ++win) {
        int count = win ? 3 : 4;
        assert(tile_for(win, 0) == READY);
        assert(tile_for(win, count + 1) == NO_TILE);
        for (int reverse = 0; reverse <= 1; ++reverse) {
            size_t cursor = 0;
            for (int i = 0; i <= count; ++i) {
                cycle_step(&cursor, count, reverse);
                int n = reverse ? count - 1 - i % count : i % count;
                assert(tile_for(win, cursor) == layouts[win][n]);
            }
        }
    }
    assert(tile_pixel(READY,21,14) && !tile_pixel(READY,26,8));
    for (int s = HALVES; s <= QUADS; ++s) {
        assert(tile_pixel(s,0,0) && tile_pixel(s,53,29));
        assert(tile_pixel(s,26,6) == (s != STACKED));
        assert(tile_pixel(s,8,14) == (s == STACKED || s == RIGHT_BIG || s == QUADS));
        assert(tile_pixel(s,40,14) == (s == STACKED || s == LEFT_BIG || s == QUADS));
    }
}
