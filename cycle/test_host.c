#include <assert.h>
#include "clock_time.h"
int main(void) {
    struct sadie_time clock = {0};
    uint8_t packet[17] = {4,23,59,58,26,12,31,3,100,'F','i','n','d','e','r'};
    assert(set_time_packet(&clock,packet,17,0));
    assert(!set_time_packet(&clock,packet,16,0));
    packet[8] = 103;
    assert(!set_time_packet(&clock,packet,17,0));
    assert(mac_valid((struct mac_status){1,"Terminal"}));
    assert(!mac_valid((struct mac_status){1,"bad\n"}));
    assert(!mac_valid((struct mac_status){4,"Finder"}));
    uint8_t v5[33] = {5,10,22,33,26,12,31,1,65};
    assert(set_time_packet(&clock,v5,33,0));
    assert(!set_time_packet(&clock,v5,32,0));
    v5[0] = 6;
    assert(set_time_packet(&clock,v5,33,0));
    assert(!set_time_packet(&clock,v5,32,0));
    assert(!mac_valid((struct mac_status){.profile=APP_COUNT}));
    for (unsigned i = 1; i < APP_COUNT; i++) assert(!!app_color(i) == (i != APP_RESERVED));
    assert(!app_color(APP_OTHER));
    assert(volume_pixel(AUDIO_UNKNOWN,34,90));
    assert(volume_pixel(AUDIO_MUTED,37,35));
    assert(!volume_pixel(0,37,35));
    assert(VOLUME_DURATION == 2000);
    for (unsigned i = 0; i <= 100; i++) {
        int filled = 0;
        for (int y = 61; y < 119; y++) filled += volume_pixel(i,30,y);
        assert(filled == (58*i+50)/100);
    }
}
