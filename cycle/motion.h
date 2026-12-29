#pragma once
#include <stdbool.h>
enum { SADIE_FRAMES = 20 };
static inline bool sadie_pixel(int x, int y, int t) {
    static const unsigned char letters[][7] = {
        {15,16,16,14,1,1,30}, {14,17,17,31,17,17,17}, {30,17,17,17,17,17,30},
        {31,4,4,4,4,4,31}, {31,16,16,30,16,16,31}
    };
    if (x < 5 || x >= 63) return false;
    if (y == 33 && t >= 10) return x < 5 + (t-9)*12;
    int i = (x-5)/12, col = (x-5)%12;
    int remaining = 6+i-t;
    int row = y-14 + (remaining > 0 ? remaining*remaining : 0)*(i%2 ? -1 : 1);
    return row >= 0 && row < 14 && col < 10 && (letters[i][row/2] & (16 >> (col/2)));
}

static inline bool wave_pixel(int x, int y, int arcs) {
    int dx = x-58, dy = 13-y, r = dx*dx + dy*dy;
    if (r <= 3) return true;
    if (dy < 0 || dx > dy || -dx > dy) return false;
    for (int i = 1; i <= arcs; i++) {
        int radius = i*3+1;
        if (r <= radius*radius && r > (radius-2)*(radius-2)) return true;
    }
    return false;
}
