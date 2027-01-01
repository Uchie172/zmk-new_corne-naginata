// SPDX-License-Identifier: MIT
// US layout + Japanese romaji IME. No Unicode helper or clipboard access.
// Emit taps only. Never wait for IME conversion in a ZMK event callback.
#pragma once

static bool custom_symbol(uint32_t key) {
    if (!IS_ENABLED(CONFIG_NAGINATA_ROMAJI_SYMBOLS)) return false;
    tap_key(Z);
    tap_key(key);
    return true;
}

static void corner(bool close) {
    if (naginata_config.os == NG_MACOS) {
        tap_key(close ? RIGHT_BRACE : LEFT_BRACE);
    } else {
        tap_key(Z);
        tap_key(close ? RIGHT_BRACKET : LEFT_BRACKET);
    }
}

static void sumi(bool close) {
    if (naginata_config.os == NG_MACOS) {
        tap_key(close ? LA(N0) : LA(N9));
    } else {
        // Google Japanese Input romaji table: zx = 【, zc = 】
        tap_key(Z);
        tap_key(close ? C : X);
    }
}

static void bracket(uint8_t action, bool close) {
    switch (action) {
    case ACT_KAGI: tap_key(close ? RIGHT_BRACKET : LEFT_BRACKET); break;
    case ACT_DOUBLE_KAGI: corner(close); break;
    case ACT_PAREN: tap_key(close ? RPAR : LPAR); break;
    case ACT_SUMI: sumi(close); break;
    }
}

static void open_bracket(uint8_t action) {
    bracket(action, false);
    if (IS_ENABLED(CONFIG_NAGINATA_PAIR_BRACKETS)) {
        bracket(action, true);
        if (IS_ENABLED(CONFIG_NAGINATA_CONFIRM_PAIRS)) tap_key(ENTER);
        tap_key(LEFT);
    }
}
