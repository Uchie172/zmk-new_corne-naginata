#include <assert.h>
#include <stdio.h>
#include "dial_state.h"

int main(void) {
    assert(sizeof(struct dial_state) == 14);
    for (int i = 0; i < 256; i++)
        assert(dial_valid((struct dial_state){.layer=i}) == (i <= 19));
    assert(input_mode(0,0,0) == 0);
    assert(input_mode(0,0,1) == INPUT_NAG);
    assert(input_mode(1,0,0) == INPUT_WIN);
    assert(input_mode(0,1,0) == (INPUT_WIN | INPUT_NAG));
    for (int f = 0; f < 256; f++) {
        int g = f & ~INPUT_MOD;
        assert(dial_valid((struct dial_state){0,0,f}) == (g < 4 || g == 16 || g == 18 || g == 24 || g == 26));
    }
    for (int mode = 0; mode < MODE_COUNT; mode++) {
        int expected[] = {mode, mode, ZOOM, PAGE_KEYS, TILE, VOLUME, ARROWS, BRIGHT,
                          mode, mode, ZOOM, PAGE_KEYS, TILE, -1, ZOOM, ZOOM, -1, VOLUME, ARROWS, -1};
        for (int layer = 0; layer <= 19; layer++) {
            assert(dial_action_for(layer, mode, false) == expected[layer]);
            assert(dial_action_for(layer, mode, true) ==
                   ((layer == 3 || layer == 11) ? SELECTING : expected[layer]));
        }
    }
    for (int b = 0; b < 256; b++)
        for (int a = 0; a < 256; a++)
            assert(dial_valid((struct dial_state){b,a,0}) == (b < MODE_COUNT && a < ACTION_COUNT));
    puts("Dial state OK");
}
