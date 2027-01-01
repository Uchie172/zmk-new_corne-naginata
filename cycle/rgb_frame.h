#pragma once
#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>
#include "rgb_keys.h"

#include "rgb_motion.h"
extern atomic_t sadie_rgb_color, sadie_fx;

// Both tick and off run on the same low-priority queue. Never replace the
// explicit off frame, even if it races a subsequent on command.
static inline int sadie_frame(const struct device *dev, struct led_rgb *frame, size_t count,
                              bool on, bool breathe, uint8_t *brightness) {
    static struct rgb_transition last;
    uint32_t color = atomic_get(&sadie_rgb_color);
    enum frame_kind kind = rgb_next_frame(&last, on, color, brightness,
                                          CONFIG_ZMK_RGB_UNDERGLOW_BRT_START);
    static struct rgb_motion motion;
    uint32_t now = k_uptime_get_32();
    unsigned flags = on ? atomic_get(&sadie_fx) : 0;
    motion_update(&motion,flags,now);
    if (kind != BLACKOUT && !(flags & (FX_NUM_SHIFT | FX_EDIT)) && (motion.pulse || (flags & FX_MOD))) {
        for (size_t i=0; i<count; ++i) {
            uint32_t c = motion_rgb(&motion,i,now);
            frame[i] = (struct led_rgb){.r=c>>16,.g=(c>>8)&255,.b=c&255};
        }
    } else if (kind != BASE_EFFECT) {
        struct led_rgb pixel = {0};
        if (kind == LAYER_COLOR) {
            pixel.r = (color >> 16) & 255;
            pixel.g = (color >> 8) & 255;
            pixel.b = color & 255;
            if (color & APP_TINT) {
                pixel.r = pixel.r * *brightness / 100;
                pixel.g = pixel.g * *brightness / 100;
                pixel.b = pixel.b * *brightness / 100;
            }
        }
        for (size_t i = 0; i < count; ++i) frame[i] = pixel;
    } else if (breathe) {
        // Stock breathe generates its own 0..100 ramp ignoring state.color.b.
        for (size_t i = 0; i < count; ++i) {
            frame[i].r = frame[i].r * *brightness / 100;
            frame[i].g = frame[i].g * *brightness / 100;
            frame[i].b = frame[i].b * *brightness / 100;
        }
    }
    return led_strip_update_rgb(dev, frame, count);
}

// Forced include scoped to ZMK's rgb_underglow.c by CMake.
#define led_strip_update_rgb(dev, frame, count) \
    sadie_frame(dev, frame, count, state.on && work->handler == zmk_rgb_underglow_tick, \
                state.current_effect == UNDERGLOW_EFFECT_BREATHE, &state.color.b)
