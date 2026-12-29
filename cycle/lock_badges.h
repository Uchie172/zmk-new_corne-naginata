#pragma once
#include <stdbool.h>
#include <stdint.h>

static inline bool lock_pixel(unsigned leds, int x, int y) {
    static const uint8_t caps[] = {14,17,16,16,16,17,14};
    int col = x-2;
    if (!(leds & 2) || y < 5 || y >= 16 || col < 0 || col >= 11) return false;
    return col < 3 || col > 7 || y < 7 || y > 13 ||
           !(caps[y-7] & (16 >> (col-3)));
}

// 13x13 glyphs, centered in a 17x17 badge. Leave unknown input sources blank.
static inline bool ime_pixel(unsigned mode, int x, int y) {
    static const uint16_t rows[][13] = {
        {0x00e0,0x01f0,0x01b0,0x0318,0x0318,0x060c,0x060c,
         0x0ffe,0x0ffe,0x0c06,0x1803,0x1803,0x1803}, // A
        {0x0100,0x0100,0x0ff8,0x0200,0x0220,0x03f8,0x066c,
         0x0a62,0x12c2,0x1382,0x1304,0x0e18,0x0060}, // あ
        {0,0x1fff,0x1fff,0x0006,0x00cc,0x00d8,0x00f0,
         0x00c0,0x0180,0x0180,0x0300,0x0600,0x0c00}, // ア
    };
    if (!mode || mode > 3 || x < 0 || x >= 17 || y < 0 || y >= 17) return false;
    if (!x || !y || x == 16 || y == 16) return true;
    return x >= 2 && x < 15 && y >= 2 && y < 15 &&
           (rows[mode-1][y-2] & (1u << (14-x)));
}
