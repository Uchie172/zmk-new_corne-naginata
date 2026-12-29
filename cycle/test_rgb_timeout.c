#include "rgb_timeout.h"
#include <assert.h>

int main(void) {
    struct rgb_plan p = rgb_next(RGB_IDLE_MS,0);
    assert(p.send && p.delay == 120000);
    p = rgb_next(120000,90000);
    assert(!p.send && p.delay == 85000);
    p = rgb_next(35000,5000);
    assert(p.send && p.delay == 35000);
    p = rgb_next(1,1);
    assert(!p.send && p.delay == 1);
    p = rgb_next(0,0);
    assert(!p.send && !p.delay);
    assert(rgb_next(120000,-5000).send);
}
