#pragma once
#include <stdbool.h>
#include <stdint.h>

enum layout { NO_TILE, READY, HALVES, STACKED, LEFT_BIG, RIGHT_BIG, QUADS };

static inline enum layout tile_for(bool windows, unsigned cursor) {
    static const enum layout mac[] = {READY, HALVES, STACKED, LEFT_BIG, RIGHT_BIG};
    // Snap suggestions are chosen by Windows. These are the observed first three.
    static const enum layout win[] = {READY, HALVES, LEFT_BIG, QUADS};
    if (windows) return cursor < 4 ? win[cursor] : NO_TILE;
    return cursor < 5 ? mac[cursor] : NO_TILE;
}

// Local coordinates in a 54 x 30 display outline.
static inline bool tile_pixel(enum layout shape, int x, int y) {
    if (shape == NO_TILE) return false;
    if (x < 2 || x >= 52 || y < 2 || y >= 28) return true;
    if (shape == READY) return y >= 14 && y < 16 && x >= 21 && x < 33 && (x - 21) % 5 < 2;
    if (shape != STACKED && x >= 26 && x < 28) return true;
    if (y < 14 || y >= 16) return false;
    return shape == STACKED || shape == QUADS ||
           (shape == LEFT_BIG && x >= 28) || (shape == RIGHT_BIG && x < 26);
}

#ifdef CONFIG_NICE_VIEW_WIDGET_STATUS
void tile_preview_update(uint8_t layer, unsigned cursor);
#endif

// Reveal the dividers from the center, leaving the monitor outline fixed.
static inline bool tile_motion(enum layout shape, int x, int y, int step) {
    if (!tile_pixel(shape,x,y)) return false;
    if (shape == READY || x < 2 || x >= 52 || y < 2 || y >= 28) return true;
    return x >= 27-step*5 && x < 27+step*5 && y >= 15-step*3 && y < 15+step*3;
}
