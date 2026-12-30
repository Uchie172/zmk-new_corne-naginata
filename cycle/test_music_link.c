#include "music_link.h"
#include <assert.h>

int main(void) {
    struct music_strip tx={.token=11}, rx={0};
    for (unsigned i=0;i<4096;i++) tx.columns[i]=i*13;
    for (unsigned w=2;w<=2048;w++) {
        tx.width[0]=w/2;
        tx.width[1]=w-w/2;
        unsigned total=strip_size(&tx);
        for (unsigned off=0;off<total;off+=12) {
            struct strip_piece p={.address=((w%8)<<13)|off};
            strip_read(&tx,&p,off);
            if (off==24 && total>36) {
                struct strip_piece gap={.address=p.address+12};
                strip_read(&tx,&gap,36);
                assert(strip_receive(&rx,&gap,1)==24);
            }
            unsigned next=off+12<total ? off+12 : total;
            assert(strip_receive(&rx,&p,2)==next);
            assert(strip_receive(&rx,&p,3)==next);
        }
        assert(music_ready(&rx) && rx.started==2 && rx.used==2*w);
        assert(!memcmp(rx.columns,tx.columns,rx.used));
    }
    struct strip_piece stop={.address=STRIP_STOP};
    assert(strip_receive(&rx,&stop,4)==STRIP_STOP && !music_ready(&rx));
}
