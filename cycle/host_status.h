#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "smart.h"

enum { AUDIO_MUTED = 101, AUDIO_UNKNOWN = 102, AUDIO_OFFLINE = 103, APP_LEN = 8 };
struct mac_status { uint8_t ime; char app[APP_LEN]; uint8_t profile; };

static inline bool mac_valid(struct mac_status s) {
    if (s.profile >= APP_COUNT || s.ime > 3) return false;
    for (int i = 0; i < APP_LEN; ++i)
        if (s.app[i] && (s.app[i] < 32 || s.app[i] > 126)) return false;
    return true;
}

enum { VOLUME_DURATION = 2000, HOST_LEN = 16 };
static inline bool volume_pixel(unsigned value, int x, int y) {
    if (y >= 31 && y < 51 && x >= 19 && x < 49) {
        int u = (x-19)/2, v = (y-31)/2;
        if (u <= 7) return (u >= 1 && v >= 3 && v <= 6) ||
            (u >= 4 && v >= 7-u && v <= 2+u);
        if (value == AUDIO_MUTED)
            return u >= 9 && v >= 2 && v < 8 && (u-9 == v-2 || u-9 == 7-v);
        return value <= 100 && value > 0 && ((u == 10 && v >= 3 && v <= 6) ||
            (value >= 50 && ((u == 13 && v >= 2 && v <= 7) || (u == 12 && (v == 1 || v == 8)))));
    }
    if (x < 15 || x >= 53 || y < 57 || y >= 123) return false;
    if (x < 17 || x >= 51 || y < 59 || y >= 121) return true;
    if (value > AUDIO_MUTED) return x >= 26 && x < 42 && y >= 89 && y < 91;
    return value <= 100 && x >= 19 && x < 49 && y < 119 &&
           y >= 119 - (58*value+50)/100;
}
