#pragma once
#include <stdint.h>
#include <stdbool.h>

// One run of ink per row, inclusive. The first six rows form the leaf.
static const uint8_t apple[][2] = {
    {19,21},{17,21},{16,20},{15,19},{15,18},{14,16},
    {6,10},{4,12},{3,26},{2,27},{1,26},{1,25},
    {0,24},{0,23},{0,23},{0,23},{0,23},{0,23},
    {0,24},{0,24},{1,25},{1,27},{1,28},{2,28},
    {2,27},{3,27},{3,26},{4,26},{5,25},{5,24},
    {6,23},{7,11}
};

static bool apple_at(int x, int y) {
    if (y == 6 || y == 7 || y == 31)
        return (x >= apple[y][0] && x <= apple[y][1]) ||
               (x >= (y == 7 ? 16 : 18) && x <= (y == 7 ? 25 : 23));
    if (y == 29 && x >= 14 && x <= 15) return false;
    if (y == 30 && x >= 12 && x <= 17) return false;
    return x >= apple[y][0] && x <= apple[y][1];
}

static inline bool logo_pixel(int x, int y, bool win) {
    int u = x - 17, v = y - 6;
    if (win) {
        int inset = (33-u)*5/33;
        return u >= 0 && u < 34 && (u < 14 || u >= 16) &&
               v >= inset && v < 34-inset && (v < 16 || v >= 18);
    }
    return u >= 0 && u < 34 && v >= 0 && v < 34 && apple_at(u*29/34, v*32/34);
}
