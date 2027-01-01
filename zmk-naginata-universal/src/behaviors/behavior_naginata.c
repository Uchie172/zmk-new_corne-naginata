/*
 * Copyright (c) 2020 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_behavior_naginata

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <drivers/behavior.h>
#include <zephyr/logging/log.h>

#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/behavior.h>

#include <zmk_naginata/naginata_func.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

// 薙刀式

#define NG_MAX_KEYS 3

// 1打鍵(同時押しチャンク)を構成するキー列。
// 薙刀式の最大同時押しは3キー。新しいチャンクを開始する時点で手前の
// pendingを即確定出力するため、未確定チャンクは常に最大1個しか保持しない。
typedef struct {
    uint32_t keys[NG_MAX_KEYS]; // 押下順に格納されたキーコード列
    uint8_t count;              // 現在のキー数(0..NG_MAX_KEYS)
} NGChord;

// 31キーを32bitの各ビットに割り当てる
#define B_Q (1UL << 0)
#define B_W (1UL << 1)
#define B_E (1UL << 2)
#define B_R (1UL << 3)
#define B_T (1UL << 4)

#define B_Y (1UL << 5)
#define B_U (1UL << 6)
#define B_I (1UL << 7)
#define B_O (1UL << 8)
#define B_P (1UL << 9)

#define B_A (1UL << 10)
#define B_S (1UL << 11)
#define B_D (1UL << 12)
#define B_F (1UL << 13)
#define B_G (1UL << 14)

#define B_H (1UL << 15)
#define B_J (1UL << 16)
#define B_K (1UL << 17)
#define B_L (1UL << 18)
#define B_SEMI (1UL << 19)

#define B_Z (1UL << 20)
#define B_X (1UL << 21)
#define B_C (1UL << 22)
#define B_V (1UL << 23)
#define B_B (1UL << 24)

#define B_N (1UL << 25)
#define B_M (1UL << 26)
#define B_COMMA (1UL << 27)
#define B_DOT (1UL << 28)
#define B_SLASH (1UL << 29)

#define B_SPACE (1UL << 30)

static NGChord pending;             // 未確定の同時押しチャンク(常に最大1個)
static uint32_t pressed_keys = 0UL; // 押しているキーのビットをたてる
static int8_t n_pressed_keys = 0;   // 押しているキーの数
static int64_t last_press_timestamp;
static uint32_t last_pressed_keycode;
static bool defer_flush;
static bool last_was_renzoku;       // pendingが連続シフトで結合されたものか
static struct k_work_delayable naginata_flush_work;

extern user_config_t naginata_config;

#if IS_ENABLED(CONFIG_NAGINATA_PERSISTENT_STATE)
static void naginata_save_work_handler(struct k_work *work) {
    (void)work;
    settings_save_one("naginata/state", &naginata_config, sizeof(naginata_config));
    LOG_DBG("Saved Naginata state: %d", naginata_config.os);
}

static struct k_work_delayable naginata_save_work;

static int naginata_settings_load_cb(const char *name, size_t len, settings_read_cb read_cb,
                                     void *cb_arg) {
    const char *next;
    if (settings_name_steq(name, "state", &next) && !next) {
        if (len != sizeof(naginata_config)) {
            return -EINVAL;
        }

        int rc = read_cb(cb_arg, &naginata_config, sizeof(naginata_config));
        if (rc >= 0) {
            LOG_INF("Loaded Naginata state: %d", naginata_config.os);
        }
        return MIN(rc, 0);
    }
    return -ENOENT;
}

SETTINGS_STATIC_HANDLER_DEFINE(naginata, "naginata", NULL, naginata_settings_load_cb, NULL, NULL);
#endif // IS_ENABLED(CONFIG_NAGINATA_PERSISTENT_STATE)

static const uint32_t ng_key[] = {
    [A - A] = B_A,     [B - A] = B_B,         [C - A] = B_C,         [D - A] = B_D,
    [E - A] = B_E,     [F - A] = B_F,         [G - A] = B_G,         [H - A] = B_H,
    [I - A] = B_I,     [J - A] = B_J,         [K - A] = B_K,         [L - A] = B_L,
    [M - A] = B_M,     [N - A] = B_N,         [O - A] = B_O,         [P - A] = B_P,
    [Q - A] = B_Q,     [R - A] = B_R,         [S - A] = B_S,         [T - A] = B_T,
    [U - A] = B_U,     [V - A] = B_V,         [W - A] = B_W,         [X - A] = B_X,
    [Y - A] = B_Y,     [Z - A] = B_Z,         [SEMI - A] = B_SEMI,   [COMMA - A] = B_COMMA,
    [DOT - A] = B_DOT, [SLASH - A] = B_SLASH, [SPACE - A] = B_SPACE, [ENTER - A] = B_SPACE,
};

static inline uint32_t ng_keybit(uint32_t kc) {
    if (kc < A || (size_t)(kc - A) >= ARRAY_SIZE(ng_key)) {
        return 0UL;
    }
    return ng_key[kc - A];
}

static inline bool chord_contains(const NGChord *c, uint32_t kc) {
    for (uint8_t i = 0; i < c->count; i++) {
        if (c->keys[i] == kc) {
            return true;
        }
    }
    return false;
}

static inline uint32_t chord_bits(const NGChord *c) {
    uint32_t bits = 0UL;
    for (uint8_t i = 0; i < c->count; i++) {
        bits |= ng_keybit(c->keys[i]);
    }
    return bits;
}

// 先押しシフト種別(6種類を1バイトで表現)
// S_NONEは押下順を問わない同時押し、それ以外は先頭に押されている必要があるシフト。
typedef enum {
    S_NONE = 0, // 同時押し(順不同)
    S_SHFT,     // Spaceシフト(先押し)
    S_DF,       // D+F 編集モード(先押し)
    S_CV,       // C+V 編集モード(先押し)
    S_JK,       // J+K 編集モード(先押し)
    S_MC,       // M+, 編集モード(先押し)
} ng_shift_t;

// 各シフト種別に対応するキービット集合
static const uint32_t shift_masks[] = {
    [S_NONE] = 0UL,
    [S_SHFT] = B_SPACE,
    [S_DF]   = B_D | B_F,
    [S_CV]   = B_C | B_V,
    [S_JK]   = B_J | B_K,
    [S_MC]   = B_M | B_COMMA,
};

// 各シフト種別で先頭から何キーをシフト部(prefix)として扱うか
static const uint8_t shift_lens[] = {
    [S_NONE] = 0,
    [S_SHFT] = 1,
    [S_DF]   = 2,
    [S_CV]   = 2,
    [S_JK]   = 2,
    [S_MC]   = 2,
};

// カナ・編集変換テーブル (12バイト固定、パディングなし)
// - ACT_KANA: kanaにローマ字文字列(最大5文字+NUL)を格納
// - その他:   ng_exec_action()のswitchで編集・カーソル操作を実行
typedef struct {
    uint32_t douji;  // 順不同の同時押しキービット集合
    uint8_t shift;   // 先押しシフト種別(ng_shift_t)
    uint8_t action;  // 実行アクション種別(ng_action_t)
    char kana[6];    // ローマ字(NUL終端)
} naginata_kanamap;

#define NG_KANA(s, d, k) { .douji = (d), .shift = (s), .action = ACT_KANA, .kana = (k) }
#define NG_ACT(s, d, a)  { .douji = (d), .shift = (s), .action = (a),      .kana = ""  }

static const naginata_kanamap ngdickana[] = {
#include <ng_layout.inc>
};

// 辞書内の完全一致数(exact_match=true)または前方一致候補数(exact_match=false)を返す(上限2)。
// 戻り値の意味:
//   0: 一致・候補なし(前のチャンクとは結合できない)
//   1: 候補が1件に確定(そのまま出力可能)
//   2: 複数候補あり、または続きのキー待ち(未完成なのでまだ確定しない)
static int count_kana_entries(const NGChord *chord, bool exact_match) {
    if (chord->count == 0 || chord->count > NG_MAX_KEYS) {
        return 0;
    }

    uint32_t k0 = ng_keybit(chord->keys[0]);
    uint32_t k1 = (chord->count >= 2) ? ng_keybit(chord->keys[1]) : 0UL;
    uint32_t k2 = (chord->count >= 3) ? ng_keybit(chord->keys[2]) : 0UL;
    uint32_t all = k0 | k1 | k2;

    int count = 0;
    for (size_t i = 0; i < ARRAY_SIZE(ngdickana); i++) {
        const naginata_kanamap *entry = &ngdickana[i];
        uint32_t smask = shift_masks[entry->shift];
        uint8_t slen = shift_lens[entry->shift];

        // エントリのシフト長slenに応じて、押下順の先頭slenキーをシフト部(prefix)、
        // 残りを順不同の同時押し部(rest)に分けて照合する
        uint32_t prefix;
        uint32_t rest;
        if (slen == 0) {
            prefix = 0UL;
            rest = all;
        } else if (slen == 1) {
            prefix = k0;
            rest = k1 | k2;
        } else {
            prefix = k0 | k1;
            rest = k2;
        }

        if (exact_match) {
            if (prefix == smask && rest == entry->douji) {
                if (++count > 1) {
                    return count;
                }
            }
        } else {
            // prefixがシフト部の部分集合かつrestが同時押し部の部分集合なら前方一致候補
            if ((prefix & ~smask) == 0UL && (rest & ~entry->douji) == 0UL) {
                // まだキーが足りない未完成候補(しぇ・編集モードの2キー目など)があれば即確定させない
                if (all != (smask | entry->douji)) {
                    return 2;
                }
                if (++count > 1) {
                    return count;
                }
            }
        }
    }

    return count;
}

// キー入力を辞書から引いて出力する
static void ng_type(const NGChord *chord) {
    LOG_DBG(">NAGINATA NG_TYPE count=%u", chord->count);

    if (chord->count == 0) {
        return;
    }

    // 右親指シフト(ENTER)の単押しはSpaceではなくEnterとして出力する
    if (chord->count == 1 && chord->keys[0] == ENTER) {
        int64_t ts = naginata_get_timestamp();
        LOG_DBG(" NAGINATA type keycode 0x%02X", ENTER);
        raise_zmk_keycode_state_changed_from_encoded(ENTER, true, ts);
        raise_zmk_keycode_state_changed_from_encoded(ENTER, false, ts);
        return;
    }

    uint32_t keyset = chord_bits(chord);
    for (size_t i = 0; i < ARRAY_SIZE(ngdickana); i++) {
        const naginata_kanamap *entry = &ngdickana[i];
        if ((shift_masks[entry->shift] | entry->douji) == keyset) {
            ng_exec_action(entry->action, entry->kana);
            LOG_DBG("<NAGINATA NG_TYPE");
            return;
        }
    }

    // 3キー同時押しの途中(例: M+Rは「しぇ(M+R+O)」の候補だがM+R単体の定義はない)で
    // 離鍵された場合など、完全一致しないときは末尾1キーを切り離して再帰的に変換する
    if (chord->count <= 1) {
        LOG_DBG("<NAGINATA NG_TYPE (no match, single key)");
        return;
    }

    NGChord head = *chord;
    head.count--;
    NGChord tail = {.keys = {chord->keys[chord->count - 1]}, .count = 1};
    ng_type(&head);
    ng_type(&tail);

    LOG_DBG("<NAGINATA NG_TYPE");
}

// 未確定チャンクを確定出力して空にする。
// 再入しないよう先にpendingを空にしてからng_typeを呼ぶ。
static void flush_pending(void) {
    if (pending.count == 0) {
        return;
    }
    NGChord chord = pending;
    pending.count = 0;
    defer_flush = false;
    k_work_cancel_delayable(&naginata_flush_work);
    ng_type(&chord);
}

// 保留中の候補1件を確定する。重なり時間の閾値を過ぎた場合に呼び出す。
static void flush_deferred_input(void) {
    if (!defer_flush) {
        return;
    }

    defer_flush = false;
    if (pending.count > 0 && count_kana_entries(&pending, false) == 1) {
        flush_pending();
    }
}

static bool is_edit_prefix(const NGChord *chord) {
    if (chord->count != 2) return false;
    uint32_t mask = chord_bits(chord);
    for (int i = S_DF; i <= S_MC; i++) {
        if (mask == shift_masks[i]) return true;
    }
    return false;
}

// Optional UI hook. Called under ng_lock, never send HID or block here.
__attribute__((weak)) void naginata_edit_changed(uint8_t mode) { (void)mode; }

static uint8_t reported_edit;
static void report_edit(void) {
    uint8_t mode = 0;
    for (int i = S_DF; i <= S_MC; ++i) {
        if ((pressed_keys & shift_masks[i]) == shift_masks[i]) {
            mode = i - S_DF + 1;
            break;
        }
    }
    if (mode != reported_edit) {
        reported_edit = mode;
        naginata_edit_changed(mode);
    }
}

#include "../universal.h"

K_MUTEX_DEFINE(ng_lock);

static void naginata_flush_work_handler(struct k_work *work) {
    (void)work;
    // Work items do not carry a key event timestamp. k_uptime_get() uses the
    // same millisecond clock as ZMK behavior events.
    k_mutex_lock(&ng_lock, K_FOREVER);
    naginata_set_timestamp(k_uptime_get());
    if (universal_active()) end_kana(false);
    else flush_deferred_input();
    k_mutex_unlock(&ng_lock);
}

// 連続シフトの補完処理。
// 編集モード(DF/CV/JK/M,)やSpace・濁音キー(F/V/J/M)を押しっぱなしのまま
// 2文字目以降を押したとき、すでに前の文字で消費されたシフトキー群を
// pressed_keysから補完してchordの先頭に付け直す。
static bool try_renzoku_shift(NGChord *chord, uint32_t keycode) {
    // 連続シフト対象のキー組(2キーシフトを優先して先に判定する)
    static const uint32_t rs[9][2] = {
        {D, F}, {C, V}, {J, K}, {M, COMMA}, {SPACE, 0}, {F, 0}, {V, 0}, {J, 0}, {M, 0},
    };
    uint32_t current = chord_bits(chord);

    for (size_t i = 0; i < ARRAY_SIZE(rs); i++) {
        uint32_t mask = ng_keybit(rs[i][0]) | (rs[i][1] ? ng_keybit(rs[i][1]) : 0UL);
        // 該当シフトが押されていない、またはすでにchordに含まれているなら即スキップ
        if ((pressed_keys & mask) != mask || (current & mask) == mask) {
            continue;
        }
        // 今押されたキー自身がシフト側の一部なら補完対象外
        if (rs[i][0] == keycode || rs[i][1] == keycode) {
            continue;
        }

        // [シフトキー群, 現在のchord...] を組み立てて辞書に完全一致するか確認
        NGChord cand = {.count = 0};
        cand.keys[cand.count++] = rs[i][0];
        if (rs[i][1]) {
            cand.keys[cand.count++] = rs[i][1];
        }
        if (cand.count + chord->count > NG_MAX_KEYS) {
            continue;
        }
        for (uint8_t j = 0; j < chord->count; j++) {
            cand.keys[cand.count++] = chord->keys[j];
        }

        if (count_kana_entries(&cand, true) > 0) {
            *chord = cand;
            return true;
        }
    }
    return false;
}

// 薙刀式の入力処理
static bool naginata_press(struct zmk_behavior_binding *binding,
                           struct zmk_behavior_binding_event event) {
    LOG_DBG(">NAGINATA PRESS");

    uint32_t keycode = binding->param1;

    switch (keycode) {
    case A ... Z:
    case SPACE:
    case ENTER:
    case DOT:
    case COMMA:
    case SLASH:
    case SEMI:
        n_pressed_keys++;
        pressed_keys |= ng_keybit(keycode); // キーの重ね合わせ

        // (1) 現在のpendingに結合するか、手前を確定して新しいチャンクを開始する
        if (keycode == SPACE || keycode == ENTER) {
            // Spaceシフトは先押し専用(後置シフト禁止)のため、
            // 直前の文字キーと結合させず、必ず手前のpendingを確定してから新規開始する
            flush_pending();
            pending.keys[0] = keycode;
            pending.count = 1;
        } else {
            last_pressed_keycode = keycode;
            last_press_timestamp = event.timestamp;

            NGChord next = pending;
            bool can_combine = false;
            if (pending.count > 0 && pending.count < NG_MAX_KEYS &&
                pending.keys[pending.count - 1] != keycode) {
                next.keys[next.count++] = keycode;
                can_combine = (count_kana_entries(&next, false) > 0);
            }

            if (can_combine) {
                pending = next;
            } else {
                flush_pending();
                pending.keys[0] = keycode;
                pending.count = 1;
            }
        }

        // (2) 押しっぱなしのシフトキー群があれば連続シフトとして先頭に補完する。
        // 連続シフト由来かどうかをlast_was_renzokuに保持し、離鍵時のロールオーバー誤分割を防ぐ。
        bool renzoku = try_renzoku_shift(&pending, keycode);
        last_was_renzoku = renzoku;

        // (3) 候補が1件に確定した場合の出力判定
        if (count_kana_entries(&pending, false) == 1) {
            // 文字キー2打鍵の結合は、重なり時間がCONFIG_NAGINATA_MIN_OVERLAP_MS未満なら
            // 離鍵時に個別打鍵へ分割される可能性があるため、即出力せず保留する。
            // 一方、Spaceシフト結合・3キー同時押し・連続シフトは分割対象外なので即出力する。
            uint8_t n_moji = 0;
            for (uint8_t i = 0; i < pending.count; i++) {
                if (pending.keys[i] != SPACE && pending.keys[i] != ENTER) {
                    n_moji++;
                }
            }
            if (CONFIG_NAGINATA_MIN_OVERLAP_MS > 0 && n_moji == 2 && !renzoku) {
                defer_flush = true;
                k_work_reschedule(&naginata_flush_work, K_MSEC(CONFIG_NAGINATA_MIN_OVERLAP_MS));
            } else {
                flush_pending();
            }
        }
        break;
    }

    LOG_DBG("<NAGINATA PRESS");

    return true;
}

static bool naginata_release(struct zmk_behavior_binding *binding,
                             struct zmk_behavior_binding_event event) {
    LOG_DBG(">NAGINATA RELEASE");

    uint32_t keycode = binding->param1;

    switch (keycode) {
    case A ... Z:
    case SPACE:
    case ENTER:
    case DOT:
    case COMMA:
    case SLASH:
    case SEMI:
        // A third key must arrive while BOTH prefix keys are actually held.
        if (is_edit_prefix(&pending) && chord_contains(&pending, keycode)) {
            flush_pending();
        }
        // (1) ロールオーバー分割判定:
        // 文字キー2打鍵の結合中(pending.count == 2、連続シフト由来でない)に、
        // 先に押した方のキーが、後から押したキーの押下から
        // CONFIG_NAGINATA_MIN_OVERLAP_MS未満で離された場合は個別打鍵として分割する。
        if (CONFIG_NAGINATA_MIN_OVERLAP_MS > 0 && pending.count == 2 && !last_was_renzoku &&
            keycode != SPACE && keycode != ENTER && keycode != last_pressed_keycode &&
            pending.keys[1] == last_pressed_keycode && chord_contains(&pending, keycode) &&
            event.timestamp - last_press_timestamp < CONFIG_NAGINATA_MIN_OVERLAP_MS) {
            NGChord first = {.keys = {pending.keys[0]}, .count = 1};
            pending.keys[0] = last_pressed_keycode;
            pending.count = 1;
            defer_flush = false;
            k_work_cancel_delayable(&naginata_flush_work);
            ng_type(&first);
        }

        // (2) 離されたキーのビットをpressed_keysから落とす
        if (n_pressed_keys > 0) {
            n_pressed_keys--;
        }
        if (n_pressed_keys == 0) {
            pressed_keys = 0UL;
        }
        pressed_keys &= ~ng_keybit(keycode);

        // (3) 離鍵に伴う確定出力:
        // - すべての薙刀式キーが離された(pressed_keys == 0)なら、残っているpendingを確定出力する
        // - まだ他キーを押下中でも、候補が1件に確定していれば出力する。
        //   ただしdefer_flush保留中は、pending自身の構成キーの離鍵時のみ確定を許す。
        if (pressed_keys == 0UL) {
            flush_pending();
        } else if (pending.count > 0 && (!defer_flush || chord_contains(&pending, keycode)) &&
                   count_kana_entries(&pending, false) == 1) {
            flush_pending();
        }
        break;
    }

    LOG_DBG("<NAGINATA RELEASE");

    return true;
}

// 薙刀式

static int behavior_naginata_init(const struct device *dev) {
    (void)dev;
    LOG_DBG("NAGINATA INIT");
    kana_down = bypass_down = 0;

    pending.count = 0;
    pressed_keys = 0UL;
    n_pressed_keys = 0;
    last_press_timestamp = 0;
    last_pressed_keycode = 0;
    defer_flush = false;
    last_was_renzoku = false;
    k_work_init_delayable(&naginata_flush_work, naginata_flush_work_handler);
#if defined(CONFIG_NAGINATA_DEFAULT_OS_WINDOWS)
    naginata_config.os = NG_WINDOWS;
#elif defined(CONFIG_NAGINATA_DEFAULT_OS_LINUX)
    naginata_config.os = NG_LINUX;
#else
    naginata_config.os = NG_MACOS;
#endif

#if IS_ENABLED(CONFIG_NAGINATA_PERSISTENT_STATE)
    k_work_init_delayable(&naginata_save_work, naginata_save_work_handler);
#endif
    return 0;
}

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
    LOG_DBG("position %d keycode 0x%02X", event.position, binding->param1);

    // F15: Windows, F16: macOS, F17: Linux
    switch (binding->param1) {
    case F15:
    case F16:
    case F17: {
#if IS_ENABLED(CONFIG_NAGINATA_PERSISTENT_STATE)
        uint8_t saved_os = naginata_config.os;
#endif
        if (binding->param1 == F15) {
            naginata_config.os = NG_WINDOWS;
        } else if (binding->param1 == F16) {
            naginata_config.os = NG_MACOS;
        } else {
            naginata_config.os = NG_LINUX;
        }
#if IS_ENABLED(CONFIG_NAGINATA_PERSISTENT_STATE)
        if (naginata_config.os != saved_os) {
            // Debounce saving to flash to reduce wear
            k_work_reschedule(&naginata_save_work, K_MSEC(CONFIG_ZMK_SETTINGS_SAVE_DEBOUNCE));
        }
#endif
        return ZMK_BEHAVIOR_OPAQUE;
    }
    default:
        break;
    }

    k_mutex_lock(&ng_lock, K_FOREVER);
    naginata_set_timestamp(event.timestamp);
    if (!universal_route(binding->param1, true, event.timestamp))
        naginata_press(binding, event);
    report_edit();
    k_mutex_unlock(&ng_lock);

    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    LOG_DBG("position %d keycode 0x%02X", event.position, binding->param1);

    k_mutex_lock(&ng_lock, K_FOREVER);
    naginata_set_timestamp(event.timestamp);
    if (!universal_route(binding->param1, false, event.timestamp))
        naginata_release(binding, event);
    report_edit();
    k_mutex_unlock(&ng_lock);

    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_naginata_driver_api = {
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
};

#define KP_INST(n)                                                                                 \
    BEHAVIOR_DT_INST_DEFINE(n, behavior_naginata_init, NULL, NULL, NULL, POST_KERNEL,              \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_naginata_driver_api);

DT_INST_FOREACH_STATUS_OKAY(KP_INST)
