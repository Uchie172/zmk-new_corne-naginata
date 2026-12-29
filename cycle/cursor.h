#pragma once
#include <stddef.h>

// Zero means no selection. Store selected index + 1 between turns.
static inline size_t cycle_step(size_t *cursor, size_t count, int reverse) {
    if (reverse) {
        *cursor = *cursor <= 1 ? count : *cursor - 1;
    } else {
        *cursor = *cursor == count ? 1 : *cursor + 1;
    }
    return *cursor - 1;
}
