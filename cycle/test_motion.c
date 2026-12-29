#include <assert.h>
#include "motion.h"
#include "tile_preview.h"

int main(void) {
    int pixels = 0;
    for (int y = -2; y < 46; y++)
        for (int x = 0; x < 68; x++) {
            for (int t = 0; t < SADIE_FRAMES; t++)
                if (sadie_pixel(x,y,t)) {
                    assert(x >= 5 && x < 63);
                    if (t == SADIE_FRAMES-1) pixels++;
                }
            for (int i = 1; i <= 3; i++)
                if (wave_pixel(x,y,i)) {
                    assert(x >= 51 && x <= 65 && y >= 3 && y <= 14);
                    assert(wave_pixel(x,y,3));
                }
        }
    assert(pixels > 300);
    for (int shape = NO_TILE; shape <= QUADS; shape++)
        for (int y = 0; y < 30; y++)
            for (int x = 0; x < 54; x++) {
                for (int i = 1; i < 5; i++)
                    if (tile_motion(shape,x,y,i)) assert(tile_motion(shape,x,y,i+1));
                assert(tile_motion(shape,x,y,5) == tile_pixel(shape,x,y));
            }
    return 0;
}
