#include <assert.h>
#include "rgb_keys.h"

int main(void) {
    for (unsigned i = 0; i <= 19; i++) {
        uint32_t c = layer_color(i, false);
        bool num = i == 2 || i == 10 || i == 14 || i == 15;
        assert((c == 0) == (i == 0 || i == 1 || i == 8 || i == 9));
        assert((c != layer_color(i, true)) == num);
        if (num) assert(c == 0xff5400 && layer_color(i, true) == 0xff0058);
        if (c) assert((c >> 16) == 255 || ((c >> 8) & 255) == 255 || (c & 255) == 255);
    }
    assert(layer_color(17,false)==layer_color(5,false));
    assert(layer_color(18,false)==layer_color(6,false));
    assert(layer_color(19,false)==layer_color(13,false));
    struct rgb_transition state = {0};
    uint8_t b = 80;
    uint32_t num = layer_color(2, false), sym = layer_color(2, true);
#define step(on, color) rgb_next_frame(&state, on, color, &b, 10)
    assert(step(true, 0) == BLACKOUT && b == 10);
    assert(step(true, 0) == BASE_EFFECT);
    b = 30;
    assert(step(true, num) == BLACKOUT);
    assert(step(true, num) == LAYER_COLOR);
    assert(step(true, sym) == BLACKOUT);
    assert(step(true, sym) == LAYER_COLOR);
    assert(step(true, num) == BLACKOUT);
    assert(step(true, num) == LAYER_COLOR);
    assert(step(true, 0) == BASE_EFFECT && b == 30);
    assert(step(true,LAYER_DARK)==BLACKOUT);
    assert(step(true,LAYER_DARK)==BLACKOUT && b==30);
    assert(step(true,0)==BASE_EFFECT && b==30);
    assert(step(true,layer_color(5,false))==BLACKOUT);
    assert(step(true,layer_color(5,false))==LAYER_COLOR);
    assert(step(false, num) == BLACKOUT);
    assert(step(true, num) == BLACKOUT && b == 10);
    assert(step(true, num) == LAYER_COLOR);
    assert(step(true, 0) == BASE_EFFECT && b == 10);
}
