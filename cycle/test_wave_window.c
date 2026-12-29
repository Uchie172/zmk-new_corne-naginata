#include <assert.h>
#include "wave_window.h"

int main(void) {
    struct wave_window w = {.profile = -1};
    wave_input(&w, 5000);
    assert(!wave_active(&w, 0));
    wave_link(&w, 0, 100);
    wave_link(&w, 0, 3000);
    assert(wave_active(&w, 3099) && !wave_active(&w, 3100));
    wave_input(&w, 4000 + INPUT_MS);
    wave_input(&w, 8900 + INPUT_MS);
    wave_link(&w, 0, 12000);
    assert(wave_active(&w, 13899) && !wave_active(&w, 13900));
    wave_link(&w, 1, 14000);
    assert(wave_active(&w, 14000));
    wave_link(&w, -1, 14100);
    assert(!wave_active(&w, 14100));
    wave_link(&w, 1, 15000);
    assert(wave_active(&w, 17999) && !wave_active(&w, 18000));
    return 0;
}
