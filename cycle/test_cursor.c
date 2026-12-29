#include <assert.h>
#include <stdio.h>
#include "cursor.h"

int main(void) {
    size_t cursor = 0;
    const char expected[] = "abcacb";
    for (int i = 0; i < 6; i++) {
        assert("abc"[cycle_step(&cursor, 3, i >= 4)] == expected[i]);
    }
    cursor = 0;
    assert(cycle_step(&cursor, 3, 0) == 0);
    cursor = 0;
    assert(cycle_step(&cursor, 3, 1) == 2);
    for (size_t n = 1; n <= 5; n++) {
        cursor = 0;
        for (size_t i = 0; i < 10000; i++) {
            assert(cycle_step(&cursor, n, 0) == i % n);
        }
        for (size_t i = 10000; i > 0; i--) {
            assert(cycle_step(&cursor, n, 1) == (i + n - 2) % n);
        }
    }
    puts("Cycle OK");
}
