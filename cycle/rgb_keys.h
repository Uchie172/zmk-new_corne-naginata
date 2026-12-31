#pragma once
#include <stdint.h>
#include <stdbool.h>

// Packed RGB. Zero lets the configured base animation pass through.
static inline uint32_t layer_color(unsigned layer, bool shift) {
    switch (layer) {
    case 2: case 10: case 14: case 15: return shift ? 0xff0058 : 0xff5400;
    case 3: case 11: return 0x7500ff; // FN
    case 4: case 12: return 0x00caff; // NAV
    case 5: case 17: return 0x00ff38; // WEB
    case 6: case 18: return 0xffb000; // MEDIA
    case 7: return 0xff0000; // SET
    case 13: case 19: return 0x2445ff; // MOD
    case 16: return 0x00ffab; // WIN thumb
    default: return 0;
    }
}

enum frame_kind { BASE_EFFECT, BLACKOUT, LAYER_COLOR };
// Zero selects the base animation. Use a separate value for sustained darkness.
#define LAYER_DARK (1u << 25)
#define APP_TINT (1u << 24)
struct rgb_transition { uint32_t color; bool awake; };

static inline enum frame_kind rgb_next_frame(struct rgb_transition *last, bool on,
                                            uint32_t color, uint8_t *brightness, uint8_t start) {
    if (!on) {
        *last = (struct rgb_transition){0};
        return BLACKOUT;
    }
    // Discard the first frame computed with the previously saved brightness.
    if (!last->awake) *brightness = start;
    bool blank = !last->awake || (color && !(color & APP_TINT) && color != last->color);
    *last = (struct rgb_transition){.color=color, .awake=true};
    return (blank || color==LAYER_DARK) ? BLACKOUT : color ? LAYER_COLOR : BASE_EFFECT;
}
