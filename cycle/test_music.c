#include <assert.h>
#include "music.h"
#include "rgb_motion.h"
int main(void) {
    struct music_strip m = {.token=42};
    uint8_t a[] = {8,0,0,2,0,1,0,12,32};
    uint8_t b[] = {8,6,0,2,3,4,5};
    assert(!music_append(&m,b,sizeof(b),0));
    assert(music_append(&m,a,sizeof(a),0) && !music_ready(&m));
    assert(!music_append(&m,b,sizeof(b)-1,0));
    assert(music_append(&m,b,sizeof(b),1) && music_ready(&m));
    assert(m.columns[5]==5 && m.started==1);
    assert(!music_append(&m,b,sizeof(b),2));
    a[4]=5;
    assert(!music_append(&m,a,sizeof(a),3));
    assert(music_offset(32,0)==-16 && music_offset(64,4000)==0);
    assert(music_offset(120,0)==0 && music_offset(120,43*MUSIC_FRAME_MS)==56);
    assert(music_offset(120,15*MUSIC_FRAME_MS)==0);
    assert(music_offset(120,27*MUSIC_FRAME_MS)==24);
    assert(music_offset(121,44*MUSIC_FRAME_MS)==57);
    assert(music_offset(120,58*MUSIC_FRAME_MS)==0);
    for (unsigned w=65; w<=1024; w++)
        for (int ms=0; ms<140000; ms+=MUSIC_FRAME_MS) {
            int x = music_offset(w,ms);
            assert(x>=0 && x+64<=w);
        }
    struct rgb_motion fx = {0};
    unsigned f = FX_LINK | FX_IME;
    motion_update(&fx,f,0);
    assert(!fx.pulse);
    motion_update(&fx,f|FX_MOD,10);
    assert(!motion_rgb(&fx,0,10) && motion_rgb(&fx,0,60));
    assert(!motion_rgb(&fx,1,60) && motion_rgb(&fx,1,160));
    motion_update(&fx,f|FX_JP,200);
    assert(motion_rgb(&fx,0,200)==0xff245b);
    motion_update(&fx,f|FX_JP,349);
    assert(motion_rgb(&fx,0,349)==0xff245b);
    motion_update(&fx,f|FX_JP,350);
    assert(!fx.pulse);
    motion_update(&fx,f,400);
    assert(motion_rgb(&fx,0,500)==0x00cfff);
    motion_update(&fx,f,550);
    assert(!fx.pulse);
    motion_update(&fx,f|FX_NAG|FX_MOD,600);
    assert(motion_rgb(&fx,0,600)==0xff245b);
    motion_update(&fx,f|FX_NAG|FX_MOD,750);
    assert(motion_rgb(&fx,1,750)==0x2d435a);
    assert(!fx.pulse);
}
