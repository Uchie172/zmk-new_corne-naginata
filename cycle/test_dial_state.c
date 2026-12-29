#include <assert.h>
#include <stdio.h>
#include "dial_state.h"

int main(void) {
    assert(sizeof(struct dial_state) == 2);
    for (int mode = 0; mode < MODE_COUNT; mode++) {
        int expected[] = {mode, SPACE_KEYS, ZOOM, PAGE_KEYS, TILE, VOLUME, ARROWS, BRIGHT,
                          mode, SPACE_KEYS, ZOOM, PAGE_KEYS, TILE, -1, ZOOM, ZOOM, -1};
        for (int layer = 0; layer <= 16; layer++) {
            assert(dial_action_for(layer, mode, false) == expected[layer]);
            assert(dial_action_for(layer, mode, true) ==
                   ((layer == 3 || layer == 11) ? SELECTING : expected[layer]));
        }
    }
    for (int b = 0; b < 256; b++)
        for (int a = 0; a < 256; a++)
            assert(dial_valid((struct dial_state){b,a}) == (b < MODE_COUNT && a < ACTION_COUNT));
    puts("Dial state OK");
}
