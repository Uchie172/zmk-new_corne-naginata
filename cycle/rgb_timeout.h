#pragma once
#include <stdint.h>
#include <stdbool.h>

enum { RGB_IDLE_MS = 120000, RGB_RENEW_MS = 5000 };
struct rgb_plan { bool send; int delay; };

// Recheck five seconds before the other half would switch off. This avoids
// continuously sending a fresh timeout while keys are being pressed.
static inline struct rgb_plan rgb_next(int left, int64_t peer_left) {
    if (left <= 0) return (struct rgb_plan){false, 0};
    if (left <= peer_left + 10) return (struct rgb_plan){false, left};
    if (peer_left <= RGB_RENEW_MS) return (struct rgb_plan){true, left};
    return (struct rgb_plan){false, peer_left - RGB_RENEW_MS};
}
