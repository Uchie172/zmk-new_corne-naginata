#include <assert.h>
#include "orbit.h"
#include "logo.h"

int main(void) {
    for (int f = 0; f <= ORBIT_END; f++) {
        int count = 0;
        for (int y = 0; y < 46; y++) {
            for (int x = 1; x < 68; x++) {
                bool dot = orbit_pixel(x,y,f,false);
                assert(dot == orbit_pixel(68-x,y,f,true));
                if (!dot) continue;
                count++;
                assert(!logo_pixel(x,y,false) && !logo_pixel(x,y,true));
            }
        }
        assert((count > 0) == (f < ORBIT_END));
    }
}
