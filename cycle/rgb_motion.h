#pragma once
#include <stdint.h>
#include <stdbool.h>

enum { FX_MOD = 1, FX_IME = 2, FX_JP = 4, FX_NAG = 8, FX_NUM_SHIFT = 16, FX_LINK = 32, FX_EDIT = 64 };
enum { LANGUAGE_FLASH_MS = 150 };
struct rgb_motion {
    unsigned previous;
    uint32_t held_at, pulse_at, pulse;
};

// Tick in milliseconds, using unsigned differences across uptime wrap.
static inline void motion_update(struct rgb_motion *m, unsigned flags, uint32_t now) {
    unsigned prev = m->previous;
    if ((flags & FX_MOD) && !(prev & FX_MOD)) m->held_at = now;
    if (!(flags & prev & FX_LINK)) m->pulse = 0;
    else {
        bool ime = (prev & flags & FX_IME) && ((prev ^ flags) & FX_JP);
        if (ime || ((prev ^ flags) & FX_NAG)) {
            m->pulse_at = now;
            m->pulse = (flags & (ime ? FX_JP : FX_NAG)) ? 0xff245b : 0x00cfff;
        }
    }
    m->previous = flags;
    if (now-m->pulse_at >= LANGUAGE_FLASH_MS) m->pulse = 0;
}

static inline uint32_t motion_rgb(const struct rgb_motion *m, unsigned column, uint32_t now) {
    if (m->pulse) return m->pulse;
    unsigned elapsed = now-m->held_at;
    if (elapsed < 50) return 0;
    unsigned phase = ((elapsed-50)/50 + 20 - (column%6)*2)%20;
    unsigned glow = phase < 5 ? (5-phase)*18 : 0;
    return ((glow/2)<<16) | ((glow*3/4)<<8) | glow;
}
