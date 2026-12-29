#include <assert.h>
#include "notice.h"
#include "lock_badges.h"

int main(void) {
    for (unsigned max = 100; max <= 360; max += 260) {
        assert(bar_width(0, max) == 0);
        assert(bar_width(max / 2, max) == 25);
        assert(bar_width(max, max) == 50);
        for (unsigned i = 1; i <= max + 1; i++) {
            assert(bar_width(i, max) >= bar_width(i-1, max));
            assert(bar_width(i, max) <= 50);
        }
    }
    for (unsigned bits = 0; bits < 256; bits++) {
        assert(lock_pixel(bits, 55, 5) == false);
        assert(lock_pixel(bits, 2, 5) == !!(bits & 2));
        assert(lock_pixel(bits, 55, 18) == false);
        for (int y = 0; y < 48; y++)
            for (int x = 0; x < 68; x++)
                if (lock_pixel(bits,x,y))
                    assert(y < 35 && (x < 13 || x >= 55));
    }
    for (unsigned mode = 0; mode <= 4; ++mode) {
        assert(ime_pixel(mode,0,0) == (mode > 0 && mode < 4));
        assert(!ime_pixel(mode,17,0));
        assert(!ime_pixel(mode,2,-1));
    }
    struct notice n = {0};
    assert(!notice_visible(n,0));
    n = notice_start(NOTICE_RGB, 100);
    assert(notice_visible(n,3099));
    assert(!notice_visible(n,3100));
    n = notice_start(NOTICE_FASTER,3000);
    assert(notice_visible(n,3100));
    assert(!notice_visible(n,6000));
}
