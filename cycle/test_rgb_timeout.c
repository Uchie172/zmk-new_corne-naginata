#include "rgb_timeout.h"
#include <assert.h>
int main(void) {
    for (int i=0;i<=18;i++)
        assert(rgb_timeout(i)==((i==5||i==6||i==17||i==18)?300000:3000));
    assert(VIEW_IDLE_MS==300000);
    assert(rgb_next(3000,0).send);
    assert(rgb_next(300000,2700).send);
    assert(rgb_next(3000,290000).send);
    struct rgb_plan p=rgb_next(3000,2400);
    assert(!p.send && p.delay==1900);
    assert(rgb_next(1100,500).send);
    p=rgb_next(300000,280000);
    assert(!p.send && p.delay==279500);
    assert(!rgb_next(1,1).send);
    assert(!rgb_next(0,0).send);
}
