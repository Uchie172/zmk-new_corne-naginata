#pragma once
#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>
#include "rgb_keys.h"

extern atomic_t sadie_rgb_color;

// Both tick and off run on the same low-priority queue. Never replace the
// explicit off frame, even if it races a subsequent on command.
static inline int sadie_frame(const struct device *dev, struct led_rgb *frame, size_t count,
                              bool on, bool breathe, uint8_t *brightness) {
    static struct rgb_transition last;
    uint32_t color = atomic_get(&sadie_rgb_color);
    enum frame_kind kind = rgb_next_frame(&last, on, color, brightness,
                                          CONFIG_ZMK_RGB_UNDERGLOW_BRT_START);
    if (kind != BASE_EFFECT) {
        struct led_rgb pixel = {0};
        if (kind == LAYER_COLOR) {
            pixel.r = color >> 16;
            pixel.g = (color >> 8) & 255;
            pixel.b = color & 255;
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
