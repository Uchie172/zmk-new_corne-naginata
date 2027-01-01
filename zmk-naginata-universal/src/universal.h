// SPDX-License-Identifier: MIT
#pragma once
#include <zmk/hid.h>

// A through slash (including Space and Enter) all fit in 64 bits. Track
// physical key downs, not the current modifier state, when routing key ups.
_Static_assert(SLASH - A < 64, "Naginata usage mask too small");
static uint64_t bypass_down;
static uint64_t kana_down;

static uint64_t route_bit(uint32_t kc) {
    return ng_keybit(kc) ? UINT64_C(1) << (kc - A) : 0;
}

static bool universal_active(void) {
    return (zmk_hid_get_explicit_mods() & CONFIG_NAGINATA_UNIVERSAL_MODS) != 0;
}

// A kana prefix cannot span a shortcut. Never emit incomplete text while
// Command/Control is already down. &ng modifiers drain it before their press.
static void end_kana(bool before_modifier) {
    if (before_modifier && !is_edit_prefix(&pending)) flush_pending();
    else {
        pending.count = 0;
        defer_flush = false;
        k_work_cancel_delayable(&naginata_flush_work);
    }
    kana_down = 0;
    pressed_keys = 0;
    report_edit();
    n_pressed_keys = 0;
    last_was_renzoku = false;
}

static bool universal_route(uint32_t kc, bool down, int64_t ts) {
    if (kc >= LCTRL && kc <= RGUI) {
        if (down && ((1U << (kc - LCTRL)) & CONFIG_NAGINATA_UNIVERSAL_MODS))
            end_kana(!universal_active());
        raise_zmk_keycode_state_changed_from_encoded(kc, down, ts);
        return true;
    }
    uint64_t bit = route_bit(kc);
    if (!bit) return false;
    if (down) {
        if (!universal_active()) {
            kana_down |= bit;
            return false;
        }
        if (n_pressed_keys) end_kana(false);
        bypass_down |= bit;
    } else if (bypass_down & bit) {
        bypass_down &= ~bit;
    } else {
        // An external &kp modifier can arrive between kana press and release.
        // Do not turn a delayed kana into e.g. Cmd+A on release.
        if (universal_active()) {
            end_kana(false);
            return true;
        }
        if (!(kana_down & bit)) return true;
        kana_down &= ~bit;
        return false;
    }
    raise_zmk_keycode_state_changed_from_encoded(kc, down, ts);
    return true;
}
