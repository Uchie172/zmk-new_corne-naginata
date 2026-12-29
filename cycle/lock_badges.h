#pragma once
#include <stdbool.h>
#include <stdint.h>

// HID LED report bits 0..2 = Num, Caps, Scroll. Inverted 11x11 badges.
static inline bool lock_pixel(unsigned leds, int x, int y) {
    static const uint8_t letters[][7] = {
        {17,25,25,21,19,19,17}, // N
        {14,17,16,16,16,17,14}, // C
        {15,16,16,14,1,1,30},   // S
    };
    int index = x < 13 ? 1 : y >= 18 ? 2 : 0;
    int col = x - (index == 1 ? 2 : 55);
    if (index == 2) y -= 13;
    if (y < 5 || y >= 16) return false;
    if (col < 0 || col >= 11 || !(leds & (1u << index))) return false;
    return col < 3 || col > 7 || y < 7 || y > 13 ||
           !(letters[index][y-7] & (16 >> (col-3)));
}
