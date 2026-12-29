#include <assert.h>
#include <string.h>
#include "dial_state.h"
#include "num_grid.h"

int main(void) {
    for (int f = 0; f < 256; f++) {
        assert(dial_valid((struct dial_state){VOLUME, ZOOM, f}) ==
               (f < 8 || (f >= 12 && f < 16)));
        assert(dial_valid((struct dial_state){ZOOM, VOLUME, f}) == (f < 4));
    }
    for (int shift = 0; shift <= 1; shift++) {
        for (int r = 0; r < 3; r++) {
            assert(strlen(num_row(false, shift, r)) == 6);
            assert(strlen(num_row(true, shift, r)) == 6);
        }
        assert(strlen(num_row(true, shift, 3)) == 3);
    }
    for (int i = 0; i < 10; i++) {
        int r = i ? 2 - (i-1)/3 : 3;
        int c = i ? 1 + (i-1)%3 : 1;
        assert(num_row(true, false, r)[c] == '0' + i);
        assert(num_row(true, true, r)[c] == ")!@#$%^&*("[i]);
    }
}
