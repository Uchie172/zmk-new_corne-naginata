#pragma once
#include <stdbool.h>

// Indexed by stable keymap layer ID, independent of display names or sensor bindings.
static inline const char *layer_badge(unsigned id) {
    static const char *const labels[] = {
        "BASE", "BASE", "NUM", "FN", "NAV", "WEB", "MEDIA", "SET",
        "BASE", "BASE", "NUM", "FN", "NAV", "MOD", "NUM", "NUM", "WIN", "WEB", "MEDIA", "MOD"
    };
    return id < sizeof(labels) / sizeof(labels[0]) ? labels[id] : "?";
}

static inline bool layer_inverted(unsigned id) {
    return id != 0 && id != 1 && id != 8 && id != 9;
}
