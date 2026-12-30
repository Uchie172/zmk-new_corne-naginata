#pragma once
#include "music.h"
// High three bits distinguish transfers. The low 13 bits count bytes,
// including the four width bytes. A reserved offset clears the screen.
enum { STRIP_MASK=8191, STRIP_STOP=8191, STRIP_STEP=12 };
struct strip_piece { uint16_t address; uint8_t data[STRIP_STEP]; };
struct strip_ack { uint16_t address; };

static inline unsigned strip_size(const struct music_strip *m) {
    return 4+2*(m->width[0]+m->width[1]);
}

static inline void strip_read(const struct music_strip *m, struct strip_piece *piece, unsigned off) {
    unsigned start = off ? 0 : 4;
    if (!off) {
        for (int i=0;i<2;i++) {
            piece->data[2*i] = m->width[i];
            piece->data[2*i+1] = m->width[i]>>8;
        }
    }
    unsigned n = strip_size(m)-off;
    if (n > STRIP_STEP) n=STRIP_STEP;
    memcpy(piece->data+start,m->columns+(off+start-4),n-start);
}

static inline unsigned strip_receive(struct music_strip *m, const struct strip_piece *piece, int64_t now) {
    unsigned off = piece->address & STRIP_MASK;
    unsigned gen = (piece->address>>13)+1;
    if (off == STRIP_STOP) {
        m->token = m->used = 0;
        return STRIP_STOP;
    }
    if (!off && gen != m->token) {
        m->token = gen;
        m->used = 0;
    }
    if (gen != m->token) return 0;
    unsigned next = m->used ? m->used+4 : 0;
    if (off != next || music_ready(m)) return next;
    unsigned n = off ? strip_size(m)-off : STRIP_STEP;
    if (n>STRIP_STEP) n=STRIP_STEP;
    if (!off) {
        unsigned size = 4+2*(piece->data[0]+256*piece->data[1]+piece->data[2]+256*piece->data[3]);
        if (n>size) n=size;
    }
    uint8_t packet[3+STRIP_STEP]={8,off,off>>8};
    memcpy(packet+3,piece->data,n);
    return music_append(m,packet,n+3,now) ? off+n : next;
}
