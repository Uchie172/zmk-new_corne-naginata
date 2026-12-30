#include <assert.h>
#include <string.h>
#include "layer_badge.h"

int main(void) {
    const char *expected[] = {"BASE","BASE","NUM","FN","NAV","WEB","MEDIA","SET",
                              "BASE","BASE","NUM","FN","NAV","MOD","NUM","NUM","WIN","WEB","MEDIA"};
    for (unsigned i = 0; i < 19; i++) {
        assert(strcmp(layer_badge(i), expected[i]) == 0);
        assert(layer_inverted(i) == (strcmp(expected[i], "BASE") != 0));
    }
    assert(strcmp(layer_badge(255), "?") == 0);
}
