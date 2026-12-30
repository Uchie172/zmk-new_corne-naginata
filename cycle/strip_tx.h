#pragma once
// All transfer state lives on the system work queue. Send a short window
// before waiting for a cumulative ACK. Lost ACKs replay the same window.
uint32_t view_strip(struct strip_piece *piece, unsigned off, unsigned *size);
static atomic_t restart_strip, ack_address=ATOMIC_INIT(-1);
static void transmit(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(tx_work,transmit);

void music_changed(bool force) {
    if (force) atomic_set(&restart_strip,1);
    k_work_reschedule(&tx_work,K_NO_WAIT);
}

static int acknowledged(const zmk_event_t *eh) {
    atomic_set(&ack_address,as_strip_ack(eh)->address);
    k_work_reschedule(&tx_work,K_NO_WAIT);
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(strip_feedback,acknowledged);
ZMK_SUBSCRIPTION(strip_feedback,strip_ack);

static void transmit(struct k_work *work) {
    static uint32_t current;
    static unsigned gen, base, cursor, tries;
    static bool done=true, failed;
    struct strip_piece piece={0};
    unsigned size;
    uint32_t token=view_strip(&piece,cursor,&size);
    int ack=atomic_set(&ack_address,-1);
    if (atomic_set(&restart_strip,0) || current!=token || (failed && ack<0)) {
        gen=(gen+1)%8;
        current=token;
        done=failed=false;
        base=cursor=tries=0;
        if (view_strip(&piece,0,&size)!=token) {
            music_changed(true);
            return;
        }
    } else if (!done && ack>=0 && (ack>>13)==gen) {
        unsigned next=ack & STRIP_MASK;
        if ((!size && next==STRIP_STOP) || (size && next==size)) done=true;
        else if (next>base && next<=cursor && next%STRIP_STEP==0) {
            base=cursor=next;
            tries=0;
        }
    }
    if (done) return;
    if (cursor>=size || cursor>=base+4*STRIP_STEP) {
        if (++tries>8) { done=failed=true; return; }
        cursor=base;
        if (view_strip(&piece,cursor,&size)!=token) {
            music_changed(true);
            return;
        }
    }
    piece.address=(gen<<13) | (size ? cursor : STRIP_STOP);
    cursor+=STRIP_STEP;
    k_work_reschedule(&tx_work,K_MSEC(cursor>=size || cursor>=base+4*STRIP_STEP ? 180 : 15));
    raise_strip_piece(piece);
}
