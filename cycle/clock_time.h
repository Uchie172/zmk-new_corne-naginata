#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "host_status.h"

struct sadie_time {
    uint32_t seconds;
    int64_t synced;
    bool valid;
    unsigned year, month, day;
};

static inline unsigned month_days(unsigned year, unsigned month) {
    static const uint8_t days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    bool leap = year%4 == 0 && (year%100 != 0 || year%400 == 0);
    return days[month-1] + (month == 2 && leap);
}

// v1: time only. v2 appends Gregorian year since 2000, month and day.
static inline bool set_time_packet(struct sadie_time *clock, const uint8_t *p,
                                   unsigned size, int64_t now) {
    if (!((size == 4 && p[0] == 1) || (size == 7 && p[0] == 2) ||
          (size == 8 && p[0] == 3 && p[7] <= 3) ||
          (((size == 22 && p[0] == 7) || (size == 17 && p[0] == 4) || (size == 33 && (p[0] == 5 || p[0] == 6))) &&
           p[7] <= 3 && p[8] <= AUDIO_UNKNOWN)) ||
        p[1] >= 24 || p[2] >= 60 || p[3] >= 60) return false;
    struct sadie_time t = {.seconds=p[1]*3600u+p[2]*60u+p[3], .synced=now, .valid=true};
    if (size >= 7) {
        t.year = 2000+p[4];
        t.month = p[5];
        t.day = p[6];
        if (!t.month || t.month > 12 || !t.day || t.day > month_days(t.year,t.month))
            return false;
    }
    *clock = t;
    return true;
}

static inline struct sadie_time rolled_time(struct sadie_time t, int64_t now) {
    if (!t.valid || !t.year) return t;
    unsigned days = (t.seconds + (now-t.synced)/1000)/86400;
    t.day += days;
    while (t.day > month_days(t.year,t.month)) {
        t.day -= month_days(t.year,t.month);
        if (++t.month == 13) { t.month = 1; ++t.year; }
    }
    t.seconds = (t.seconds+(now-t.synced)/1000)%86400;
    t.synced = now;
    return t;
}

static inline void date_read(struct sadie_time t, int64_t now, char out[10]) {
    if (!t.year) { out[0] = 0; return; }
    t = rolled_time(t,now);
    out[0] = '0'+t.month/10;
    out[1] = '0'+t.month%10;
    out[2] = '/';
    out[3] = '0'+t.day/10;
    out[4] = '0'+t.day%10;
    // Gregorian weekday, Sunday = 0. Use the rolled-over date.
    static const int offset[] = {0,3,2,5,0,3,5,1,4,6,2,4};
    static const char names[][4] = {"SUN","MON","TUE","WED","THU","FRI","SAT"};
    unsigned y = t.year - (t.month < 3);
    unsigned day = (y + y/4 - y/100 + y/400 + offset[t.month-1] + t.day) % 7;
    out[5] = ' ';
    for (int i = 0; i < 4; i++) out[6+i] = names[day][i];
}

// Keep the compact music date unchanged. BASE uses two separate strings.
static inline void base_date_read(struct sadie_time t, int64_t now, char out[10]) {
    date_read(t,now,out);
    if (!out[0]) return;
    out[5]=0;
    out[7]+='a'-'A';
    out[8]+='a'-'A';
}

static inline void clock_read(struct sadie_time clock, int64_t now, char out[6]) {
    unsigned minutes = (clock.seconds + (now-clock.synced)/1000) / 60 % 1440;
    unsigned h = minutes/60, m = minutes%60;
    out[0] = '0'+h/10;
    out[1] = '0'+h%10;
    out[2] = ':';
    out[3] = '0'+m/10;
    out[4] = '0'+m%10;
    out[5] = 0;
}
