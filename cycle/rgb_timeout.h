#pragma once
#include <stdint.h>
#include <stdbool.h>

enum { RGB_IDLE_MS = 3000, VIEW_IDLE_MS = 300000, RGB_RENEW_MS = 500 };
static inline int rgb_timeout(unsigned layer) {
    return layer==5 || layer==6 || layer==17 || layer==18 ? VIEW_IDLE_MS : RGB_IDLE_MS;
}
struct rgb_plan { bool send; int delay; };

// Recheck half a second before the other half would switch off. This avoids
// continuously sending a fresh timeout while keys are being pressed.
static inline struct rgb_plan rgb_next(int left, int64_t peer_left) {
    if (left <= 0) return (struct rgb_plan){false, 0};
    // Entering or leaving Browse/Media changes the deadline on both halves.
    if (peer_left > left + 10 || (left > RGB_IDLE_MS && peer_left <= RGB_IDLE_MS))
        return (struct rgb_plan){true, left};
    if (left <= peer_left + 10) return (struct rgb_plan){false, left};
    if (peer_left <= RGB_RENEW_MS) return (struct rgb_plan){true, left};
    return (struct rgb_plan){false, peer_left - RGB_RENEW_MS};
}
