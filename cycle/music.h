#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

struct music_strip {
    uint32_t token;
    int64_t started;
    unsigned used, width[2];
    uint8_t columns[4096];
};

static inline bool music_ready(const struct music_strip *m) {
    return m->token && m->used && m->used == (m->width[0] + m->width[1])*2;
}

// Packet 8 carries the little-endian byte offset followed by the next strip.
// The first four strip bytes hold the two widths, then 16-bit vertical columns.
static inline bool music_append(struct music_strip *m, const uint8_t *p, unsigned n, int64_t now) {
    if (!m->token || n < 5 || p[0] != 8 || !(n & 1)) return false;
    unsigned offset = p[1] | (p[2]<<8);
    p += 3;
    n -= 3;
    if (!offset) {
        if (n < 6) return false;
        unsigned a = p[0] | (p[1]<<8), b = p[2] | (p[3]<<8);
        if (!a || !b || a > 1024 || b > 1024) return false;
        m->width[0] = a;
        m->width[1] = b;
        m->used = 0;
        p += 4;
        n -= 4;
    } else if (!m->used || offset != m->used + 4) return false;
    if (n > (m->width[0]+m->width[1])*2 - m->used) return false;
    memcpy(m->columns+m->used, p, n);
    m->used += n;
    if (music_ready(m)) m->started = now;
    return true;
}

// Two pixels per frame, with a 1.25 s reading pause at each end.
enum { MUSIC_FRAME_MS = 83, MUSIC_PAUSE_FRAMES = 15 };
static inline int music_offset(unsigned width, int64_t ms) {
    if (width <= 64) return -(int)((64-width)/2);
    unsigned end = width-64;
    unsigned steps = (end+1)/2;
    unsigned frame = (ms/MUSIC_FRAME_MS) % (steps + 2*MUSIC_PAUSE_FRAMES);
    if (frame < MUSIC_PAUSE_FRAMES) return 0;
    unsigned step = frame - MUSIC_PAUSE_FRAMES;
    return step >= steps ? end : 2*step;
}
