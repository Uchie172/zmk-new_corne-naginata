#pragma once
#include <stdint.h>
#include <stdbool.h>

// Elliptical path centered on the existing 68x46 logo area.
// Use the opposite direction on the right half.
enum { ORBIT_STEPS = 24, ORBIT_TAIL = 4, ORBIT_END = 27, ORBIT_MS = 50 };
static inline bool orbit_pixel(int x, int y, int frame, bool right) {
    static const uint8_t xy[ORBIT_STEPS][2] = {
        {34,2},{42,2},{50,3},{56,5},{60,10},{62,16},
        {62,23},{62,30},{60,36},{56,40},{50,42},{42,43},
        {34,43},{26,43},{18,42},{12,40},{8,36},{6,30},
        {6,23},{6,16},{8,10},{12,5},{18,3},{26,2}
    };
    if (frame < 0 || frame >= ORBIT_END) return false;
    for (int i = 0; i < ORBIT_TAIL; i++) {
        int step = frame - i;
        if (step < 0 || step >= ORBIT_STEPS) continue;
        if (right) step = (ORBIT_STEPS - step) % ORBIT_STEPS;
        int dx = x - xy[step][0], dy = y - xy[step][1];
        static const uint8_t radius_sq[] = {4, 2, 1, 0};
        if (dx*dx + dy*dy <= radius_sq[i]) return true;
    }
    return false;
}
