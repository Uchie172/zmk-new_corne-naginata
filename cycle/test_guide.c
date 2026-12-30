#include "guide_list.h"
#include <assert.h>
#include <string.h>

int main(void) {
    for (int layer=0;layer<=18;layer++) for (int side=0;side<2;side++) {
        const struct guide_row *rows=guide_list(layer,side);
        if (!rows) continue;
        unsigned i=0;
        for (;rows[i].key;i++) {
            int x=12;
            for (const char *c=rows[i].action;*c;c++) {
                int w=guide_width(*c);
                bool visible=false;
                for (int col=0;col<w-1;col++) for (int y=0;y<7;y++)
                    visible |= guide_dot(*c,col,y);
                assert(visible == (*c!=' '));
                x+=w;
            }
            assert(x-1<=68);
        }
        assert(i<=11);
    }
    assert(guide_list(17,false)==win_browse_left && !guide_list(17,true));
    assert(guide_list(18,false)==vlc_left && !guide_list(18,true));
    for (int i=0;i<9;i++) assert(win_browse_left[i].key=="ASFVRTGQW"[i]);
    for (int i=0;i<11;i++) assert(vlc_left[i].key=="ASERTDFGCVB"[i]);
    assert(!strcmp(win_browse_left[3].action,"Tab Search"));
    assert(!strcmp(vlc_left[5].action,"Next Frame"));
    assert(!strcmp(vlc_left[7].action,"Show Time"));
    assert(guide_list(6,false)==media_left && !guide_list(6,true));
    for (int i=0;i<11;i++) assert(media_left[i].key=="ASERTDFGCVB"[i]);
    assert(!media_left[11].key);
    assert(guide_list(5,false)==browse_left && !guide_list(5,true));
    for (int i=0;i<9;i++) assert(browse_left[i].key=="ASFVRTGQW"[i]);
    assert(!browse_left[9].key && !strcmp(browse_left[3].action,"Tab View"));
    const char *order="ESDFAGZBRV";
    for (unsigned i=0;i<strlen(order);i++) assert(mac_nav_left[i].key==order[i]);
    assert(!mac_nav_left[strlen(order)].key);
    assert(!strcmp(mac_fn_right[2].action,"Excel:"));
    for (int i=0;i<7;i++) assert(mac_fn_right[i].key=="NM JKL "[i]);
    assert(!mac_fn_right[7].key);
    assert(!guide_list(3,false) && !guide_list(11,false));
    assert(!guide_list(2,true) && !guide_list(2,false));
    assert(!strcmp(mac_nav_right[2].action,"Mission Control"));
    assert(mac_nav_right[8].key=='M' && !mac_nav_right[9].key);
}
