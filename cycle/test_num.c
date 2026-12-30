#include <assert.h>
#include <string.h>
#include "dial_state.h"
#include "num_grid.h"

int main(void) {
    for (int f = 0; f < 256; f++) {
        int g = f & ~INPUT_MOD;
        assert(dial_valid((struct dial_state){VOLUME, ZOOM, f}) ==
               (g < 8 || (g >= 12 && g < 16)));
        assert(dial_valid((struct dial_state){ZOOM, VOLUME, f}) == (g < 4));
    }
    for (int shift = 0; shift <= 1; shift++) {
        for (int r = 0; r < 3; r++) {
            assert(strlen(num_row(false, shift, r)) == 6);
            assert(strlen(num_row(true, shift, r)) == 6);
        }
        assert(strlen(num_row(true, shift, 3)) == 3);
    }
    for (int r = 0; r < 3; r++) {
        assert(num_row(true, false, r)[0] == "/-="[r]);
        assert(num_row(true, true, r)[5] == ' ');
        assert(num_row(true, false, r)[5] != ' ');
        assert(num_row(true, true, r)[0] == ' ');
    }
    assert(num_row(false, false, 2)[4] == 92);
    assert(num_row(false, true, 2)[4] == ' ');
    assert(!strcmp(num_row(true, true, 3), "E  "));
    assert(!strcmp(num_row(true, false, 3), "E0."));
    for (int i = 0; i < 10; i++) {
        int r = i ? 2 - (i-1)/3 : 3;
        int c = i ? 1 + (i-1)%3 : 1;
        assert(num_row(true, false, r)[c] == '0' + i);
        assert(num_row(true, true, r)[c] == " !@#$%^&*("[i]);
    }
}
