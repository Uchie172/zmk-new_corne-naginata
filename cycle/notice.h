#pragma once
#include <stdint.h>
#include <stdbool.h>
enum notice_kind { NOTICE_NONE, NOTICE_RGB, NOTICE_FASTER, NOTICE_SLOWER };
struct notice { int64_t until; enum notice_kind kind; };
static inline bool notice_visible(struct notice n, int64_t now) {
    return n.kind != NOTICE_NONE && now < n.until;
}
static inline struct notice notice_start(enum notice_kind kind, int64_t now) {
    return (struct notice){.until = now + 3000, .kind = kind};
}
void show_notice(enum notice_kind kind);

// 50 drawable pixels inside the bar outline.
static inline unsigned bar_width(unsigned value, unsigned maximum) {
    if (!maximum) return 0;
    if (value >= maximum) return 50;
    return (value * 50 + maximum / 2) / maximum;
}
