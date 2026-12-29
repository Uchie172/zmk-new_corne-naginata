#pragma once
#include <stdint.h>
#include <stdbool.h>

enum { LINK_MS = 3000, INPUT_MS = 5000, RENEW_MS = 1000 };

// A negative profile means the stock transport icon owns the area.
struct wave_window {
    int profile;
    int64_t until;
};

static inline void wave_link(struct wave_window *w, int profile, int64_t now) {
    if (profile == w->profile) return;
    w->profile = profile;
    w->until = profile < 0 ? 0 : now + LINK_MS;
}

static inline void wave_input(struct wave_window *w, int64_t end) {
    if (w->profile >= 0 && end > w->until) w->until = end;
}

static inline bool wave_active(const struct wave_window *w, int64_t now) {
    return w->profile >= 0 && now < w->until;
}
