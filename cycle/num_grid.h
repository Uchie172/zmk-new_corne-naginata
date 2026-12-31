#pragma once
#include <stdbool.h>

// Five main columns per half. The right thumb row stays separate.
static inline char num_key(bool right, int row, int col) {
    return (right ? "YUIOPHJKL;NM,.=" : "QWERTASDFGZXCVB")[row*5+col];
}

static inline const char *num_row(bool right, bool shift, int row) {
    static const char *const left_keys[2][3] = {
       {"[];'~", "():\"&", "{}|\\`"},
       {"     ", "     ", "     "},
    };
    static const char *const right_keys[2][4] = {
       {"/789*", "-456+", "=123<", "E0."},
       {" &*( ", " $%^ ", " !@# ", "E  "},
    };
    return right ? right_keys[shift][row] : left_keys[shift][row];
}
