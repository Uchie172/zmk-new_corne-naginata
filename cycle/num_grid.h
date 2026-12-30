#pragma once
#include <stdbool.h>

// US key legends. Pair macros use their opening symbol.
static inline const char *num_row(bool right, bool shift, int row) {
    static const char *const left_keys[2][3] = {
        {" [];'~", " ():\"&", " {}|\\`"},
        {" {}:\"~", " ():\"&", " {}||~"},
    };
    static const char *const right_keys[2][4] = {
        {"/789*%", "-456+\\", "=123<$", "E0."},
        {"/&*(*%", "-$%^+|", "+!@#<$", "E)>"},
    };
    return right ? right_keys[shift][row] : left_keys[shift][row];
}
