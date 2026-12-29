#include <assert.h>
#include <stdio.h>
#include "menu.h"

int main(void) {
    struct menu m = {0};
    assert(m.mode == VOLUME && m.page == CLOSED);
    for (int active = 0; active < 5; ++active) {
        for (int reverse = 0; reverse <= 1; ++reverse) {
            for (int n = 0; n < 10; ++n) {
                m.page = CLOSED;
                assert(menu_click(&m, active) == -1 && m.page == ROOT);
                menu_turn(&m, reverse, 5);
                assert(menu_click(&m, active) == -1 && m.page == PROFILE);
                assert(m.choice == active);
                for (int i = 0; i < n; i++) menu_turn(&m, reverse, 5);
                int target = (active + (reverse ? 10 - n : n)) % 5;
                assert(m.choice == target);
                assert(menu_click(&m, active) == target && m.page == DONE);
                assert(menu_click(&m, active) == -1 && m.mode == VOLUME);
            }
        }
    }
    for (unsigned i = 0; i < 12; ++i) {
        m.page = CLOSED;
        assert(menu_click(&m, 0) == -1 && m.choice == 0);
        assert(menu_click(&m, 0) == -1 && m.page == DIAL);
        assert(m.choice == i % MODE_COUNT);
        menu_turn(&m, false, 5);
        assert(m.mode == i % MODE_COUNT);
        assert(menu_click(&m, 0) == -1 && m.mode == (i + 1) % MODE_COUNT);
    }
    puts("Menu OK");
}
