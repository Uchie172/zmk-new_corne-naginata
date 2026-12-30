#pragma once
#include <stdbool.h>
#include <stdint.h>

// Seven rows of three-bit pixels, written in octal from top to bottom.
// < and > are rendered as five-pixel arrows.
static const uint32_t guide_letters[128] = {
    ['A']=02555755, ['B']=06556556, ['C']=03444443, ['D']=06555556,
    ['E']=07446447, ['F']=07446444, ['G']=03444553, ['H']=05557555,
    ['I']=07222227, ['J']=01111152, ['K']=05556555, ['L']=04444447,
    ['M']=05777555, ['N']=05577555, ['O']=02555552, ['P']=06556444,
    ['Q']=02555573, ['R']=06556555, ['S']=03442116, ['T']=07222222,
    ['U']=05555557, ['V']=05555552, ['W']=05557775, ['X']=05552555,
    ['Y']=05552222, ['Z']=07112247,
    ['a']=00061757, ['b']=04465556, ['c']=00034443, ['d']=01135553,
    ['e']=00025743, ['f']=01227222, ['g']=00035316, ['h']=04465555,
    ['i']=02022222, ['j']=01011116, ['k']=04455655, ['l']=02222222,
    ['m']=00057755, ['n']=00065555, ['o']=00025552, ['p']=00065644,
    ['q']=00035311, ['r']=00034444, ['s']=00034216, ['t']=02272221,
    ['u']=00055553, ['v']=00055552, ['w']=00055775, ['x']=00055255,
    ['y']=00055316, ['z']=00071247,
    ['0']=02555552, ['3']=06112116, ['5']=07446116, ['6']=03446552,
    ['7']=07112222, ['8']=02552552, ['9']=02553116, [':']=00020200, ['1']=02622227, ['2']=02511247, ['4']=05557111, ['+']=00027200,
    ['/']=00112240, ['.']=00000002, ['-']=00007000,
};

static inline int guide_width(char c) {
    if (c=='i' || c=='l' || c=='.') return 2;
    if (c==' ') return 3;
    if (c=='<' || c=='>') return 6;
    return 4;
}
static inline bool guide_dot(char c,int x,int y) {
    if (c=='<' || c=='>') {
        if (c=='>') x=4-x;
        return y==3 || (x<=2 && (y==3-x || y==3+x));
    }
    if (guide_width(c)==2) x=1;
    return guide_letters[(unsigned char)c] & (1u << (20-y*3-x));
}

struct guide_row { char key; const char *action; };
static const struct guide_row vlc_left[] = {
    {'A',"Prev Video"}, {'S',"Next Video"},
    {'E',"Audio"}, {'R',"Sub Track"}, {'T',"Sub Toggle"},
    {'D',"Next Frame"}, {'F',"Full Screen"}, {'G',"Show Time"},
    {'C',"Speed 1x"}, {'V',"Speed -"}, {'B',"Speed +"}, {0}
};
static const struct guide_row win_browse_left[] = {
    {'A',"Prev Tab"}, {'S',"Next Tab"}, {'F',"Close Tab"}, {'V',"Tab Search"},
    {'R',"Reader"}, {'T',"Translate"}, {'G',"Read Later"},
    {'Q',"Speed -"}, {'W',"Speed +"}, {0}
};
static const struct guide_row media_left[] = {
    {'A',"Prev Video"}, {'S',"Next Video"},
    {'E',"Audio"}, {'R',"Sub Track"}, {'T',"Sub Toggle"},
    {'D',"PiP"}, {'F',"Full Screen"}, {'G',"Options"},
    {'C',"Speed 1x"}, {'V',"Speed -"}, {'B',"Speed +"}, {0}
};
static const struct guide_row browse_left[] = {
    {'A',"Prev Tab"}, {'S',"Next Tab"}, {'F',"Close Tab"}, {'V',"Tab View"},
    {'R',"Reader"}, {'T',"Translate"}, {'G',"Read Later"},
    {'Q',"Speed -"}, {'W',"Speed +"}, {0}
};
static const struct guide_row mac_nav_right[] = {
    {'Y',"Full Screen"}, {'U',"Desktop"}, {'I',"Mission Control"}, {'O',"App Expose"},
    {'H',"Stage Manager"}, {'J',"< Spaces"}, {'K',"Spaces >"},
    {'N',"Notification"}, {'M',"App Switch"}, {0}
};
static const struct guide_row mac_nav_left[] = {
    {'E',"Up"}, {'S',"Left"}, {'D',"Down"}, {'F',"Right"},
    {'A',"Line Start"}, {'G',"Line End"}, {'Z',"< Word"}, {'B',"Word >"},
    {'R',"Page Up"}, {'V',"Page Down"}, {0}
};
static const struct guide_row mac_fn_right[] = {
    {'N',"Shot Screen"}, {'M',"Shot Area"}, {' ',"Excel:"},
    {'J',"Cmd+1"}, {'K',"Ctrl+U"}, {'L',"F4"}, {' ',"- Shift Cmd"}, {0}
};
static const struct guide_row win_nav_right[] = {
    {'U',"Desktop"}, {'I',"Task View"}, {'J',"< Desktop"}, {'K',"Desktop >"},
    {'N',"Notification"}, {'M',"App Switch"}, {0}
};
static const struct guide_row win_nav_left[] = {
    {'E',"Up"}, {'S',"Left"}, {'D',"Down"}, {'F',"Right"},
    {'A',"Home"}, {'G',"End"}, {'Z',"< Word"}, {'B',"Word >"},
    {'R',"Page Up"}, {'V',"Page Down"}, {' ',"- Shift -"}, {0}
};
static const struct guide_row win_fn_right[] = {
    {'Y',"Print Screen"}, {'U',"Snip Area"}, {'L',"F4"}, {' ',"- Shift Ctrl"}, {0}
};

static inline const struct guide_row *guide_list(int layer,bool right) {
    switch (layer) {
    case 18: return right ? 0 : vlc_left;
    case 17: return right ? 0 : win_browse_left;
    case 6: return right ? 0 : media_left;
    case 5: return right ? 0 : browse_left;
    case 4: return right ? mac_nav_right : mac_nav_left;
    case 12: return right ? win_nav_right : win_nav_left;
    case 3: return right ? mac_fn_right : 0;
    case 11: return right ? win_fn_right : 0;
    default: return 0;
    }
}
