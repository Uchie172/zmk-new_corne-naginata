#include "clock_time.h"
#include <assert.h>
#include <string.h>
int main(void) {
    struct sadie_time clock = {0};
    uint8_t p[] = {1,23,59,59};
    char buf[10];
    assert(!clock.valid && !set_time_packet(&clock,p,3,0));
    assert(set_time_packet(&clock,p,4,100));
    clock_read(clock,1099,buf);
    assert(!strcmp(buf,"23:59"));
    clock_read(clock,1100,buf);
    assert(!strcmp(buf,"00:00"));
    clock_read(clock,1100LL+50LL*86400000+9*3600000+5*60000,buf);
    assert(!strcmp(buf,"09:05"));
    for (int i=0;i<4;i++) {
        uint8_t saved=p[i];
        p[i]=255;
        assert(!set_time_packet(&clock,p,4,200));
        p[i]=saved;
    }
    assert(clock.synced==100);
    date_read(clock,1100,buf);
    assert(!buf[0]);
    uint8_t wed[] = {2,23,59,59,26,12,29};
    assert(set_time_packet(&clock,wed,7,0));
    struct sadie_time midnight = rolled_time(clock,1000);
    date_read(midnight,1000,buf);
    assert(!strcmp(buf,"12/30 WED") && midnight.seconds==0);
    base_date_read(clock,1000,buf);
    assert(!strcmp(buf,"12/30") && !strcmp(buf+6,"Wed"));
    base_date_read(clock,1000+5LL*86400000,buf);
    assert(!strcmp(buf,"01/04") && !strcmp(buf+6,"Mon"));
    uint8_t date[] = {2,23,59,59,24,2,28};
    assert(set_time_packet(&clock,date,7,0));
    date_read(clock,1000,buf);
    assert(!strcmp(buf,"02/29 THU"));
    date_read(clock,86401000,buf);
    assert(!strcmp(buf,"03/01 FRI"));
    date[4]=100; // 2100
    date[6]=29;
    assert(!set_time_packet(&clock,date,7,0));
    date[5]=12;
    date[6]=31;
    assert(set_time_packet(&clock,date,7,0));
    date_read(clock,1000,buf);
    assert(!strcmp(buf,"01/01 SAT"));
    date_read(clock,86400000LL*59+1000,buf);
    assert(!strcmp(buf,"03/01 TUE"));
    date[5]=13;
    assert(!set_time_packet(&clock,date,7,0));
    assert(!set_time_packet(&clock,date,4,0));
    uint8_t v3[] = {3,23,59,59,26,12,30,2};
    assert(set_time_packet(&clock,v3,8,0));
    date_read(clock,0,buf);
    assert(!strcmp(buf,"12/30 WED"));
    date_read(clock,1000,buf);
    assert(!strcmp(buf,"12/31 THU"));
    v3[7] = 4;
    assert(!set_time_packet(&clock,v3,8,0));
}
