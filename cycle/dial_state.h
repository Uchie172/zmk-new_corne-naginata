#pragma once
#include "menu.h"
#include "host_status.h"

enum dial_action { SPACE_KEYS = MODE_COUNT, TILE, ARROWS, BRIGHT, SELECTING, ACTION_COUNT };
enum input_flags { INPUT_WIN = 1, INPUT_NAG = 2, INPUT_NUM = 4, INPUT_SHIFT = 8, INPUT_OPTION = 16, INPUT_MOD = 32 };
struct dial_state { uint8_t base, action, flags, layer; struct mac_status mac; };

static inline uint8_t input_mode(bool win, bool win_nag, bool mac_nag) {
    return ((win || win_nag) ? INPUT_WIN : 0) | ((mac_nag || win_nag) ? INPUT_NAG : 0);
}

// Layer IDs from eyelash_corne.keymap. Layers 13, 16 and 19 have no sensor binding.
static inline int dial_action_for(int layer, int base, bool selecting) {
    switch (layer) {
    case 0: case 8: return base;
    case 1: case 9: return base;
    case 2: case 10: case 14: case 15: return ZOOM;
    case 3: case 11: return selecting ? SELECTING : PAGE_KEYS;
    case 4: case 12: return TILE;
    case 5: case 17: return VOLUME;
    case 6: case 18: return ARROWS;
    case 7: return BRIGHT;
    default: return -1;
    }
}

static inline uint8_t grid_flags(uint8_t flags, int layer, bool option, bool shift) {
    if (layer == 2 || layer == 10 || layer == 14 || layer == 15)
        return flags | INPUT_NUM | (shift ? INPUT_SHIFT : 0);
    if (option && !(flags & INPUT_WIN) && (layer == 0 || layer == 1))
        return flags | INPUT_OPTION | (shift ? INPUT_SHIFT : 0);
    return flags;
}

static inline bool dial_valid(struct dial_state s) {
    return mac_valid(s.mac) && s.layer <= 19 && s.base < MODE_COUNT && s.action < ACTION_COUNT && s.flags < 64 &&
           (!(s.flags & INPUT_OPTION) || (!(s.flags & (INPUT_WIN | INPUT_NUM)) && s.base == s.action)) &&
           (!(s.flags & INPUT_SHIFT) || (s.flags & (INPUT_NUM | INPUT_OPTION))) &&
           (!(s.flags & INPUT_NUM) || s.action == ZOOM);
}

#ifdef CONFIG_ZMK_SPLIT_RELAY_EVENT
void dial_sync_changed(void);
#else
static inline void dial_sync_changed(void) {}
#endif
struct dial_state dial_current(void);
