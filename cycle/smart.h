#pragma once
#include <stdint.h>

// Wire IDs match SmartApp in Host.swift.
enum sadie_profile {
    APP_OTHER, APP_FINDER, APP_SAFARI, APP_MUSIC, APP_PS, APP_CODE, APP_PREVIEW,
    APP_CHROME, APP_RESERVED, APP_EXCEL, APP_PPT, APP_CODEX, APP_COUNT
};

static inline const char *smart_name(unsigned app) {
    switch (app) {
    case APP_FINDER: return "FILE";
    case APP_SAFARI: case APP_CHROME: case APP_CODE: return "TAB";
    case APP_PS: return "BRUSH";
    case APP_PREVIEW: return "ZOOM";
    default: return "VOL";
    }
}

static inline uint32_t app_color(unsigned app) {
    static const uint32_t colors[APP_COUNT] = {
        0, 0x00adff, 0x003bff, 0xff0044, 0x00daff, 0x006aff, 0x63c0ff,
        0xffbc00, 0, 0x00ff70, 0xff3900, 0x9200ff
    };
    return app < APP_COUNT ? colors[app] : 0;
}
