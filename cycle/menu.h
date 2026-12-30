#pragma once
#include <stdbool.h>
#include <stdint.h>

enum page { CLOSED, ROOT, DIAL, PROFILE, DONE };
enum mode { VOLUME, PAGE_KEYS, ZOOM, TRACK, SMART_DIAL, MODE_COUNT };
struct menu {
    enum page page;
    enum mode mode;
    uint8_t choice;
    bool bluetooth;
};

static inline void menu_turn(struct menu *m, bool reverse, int profiles) {
    int count = m->page == ROOT ? 2 : m->page == PROFILE ? profiles : MODE_COUNT;
    if (m->page != CLOSED && m->page != DONE) {
        m->choice = (m->choice + (reverse ? count - 1 : 1)) % count;
    }
}

// Only a third click on the profile page can request a Bluetooth change.
static inline int menu_click(struct menu *m, int active) {
    switch (m->page) {
    case CLOSED:
        m->choice = 0;
        m->page = ROOT;
        break;
    case ROOT:
        m->bluetooth = m->choice == 1;
        m->page = m->bluetooth ? PROFILE : DIAL;
        m->choice = m->bluetooth ? active : m->mode;
        break;
    case DIAL:
        m->mode = m->choice;
        m->page = DONE;
        break;
    case PROFILE:
        m->page = DONE;
        return m->choice;
    case DONE:
        break;
    }
    return -1;
}
