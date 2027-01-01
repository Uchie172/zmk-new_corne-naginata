#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <dt-bindings/zmk/keys.h>
#define CONFIG_NAGINATA_MIN_OVERLAP_MS 50
#define CONFIG_NAGINATA_PERSISTENT_STATE 0
#define IS_ENABLED(x) (x)
#define LOG_MODULE_DECLARE(...)
#define LOG_DBG(...)
#define ARRAY_SIZE(x) (sizeof(x)/sizeof((x)[0]))
#define DT_INST_FOREACH_STATUS_OKAY(...)
#define K_MUTEX_DEFINE(x)
#define k_mutex_lock(...)
#define k_mutex_unlock(...)
#define ZMK_BEHAVIOR_OPAQUE 0
struct device {};
struct k_work {};
struct k_work_delayable { bool armed; };
#define k_work_reschedule(w,t) ((w)->armed=true)
#define k_work_cancel_delayable(w) ((w)->armed=false)
#define k_work_init_delayable(w,h) ((w)->armed=false)
struct zmk_behavior_binding { uint32_t param1; };
struct zmk_behavior_binding_event { int64_t timestamp; };
typedef int (*handler)(struct zmk_behavior_binding *, struct zmk_behavior_binding_event);
struct behavior_driver_api {handler binding_pressed, binding_released;};
static int64_t now;
static int64_t k_uptime_get(void) {return now;}
static unsigned mods, used;
static uint32_t output[256];
static bool held[256];
static unsigned zmk_hid_get_explicit_mods(void) {return mods;}
static void raise_zmk_keycode_state_changed_from_encoded(uint32_t k,bool down,int64_t ts) {
    assert(ts<=now);
    unsigned id=k&255;
    assert(held[id]!=down);
    held[id]=down;
    if (k>=LCTRL && k<=RGUI) {
        if (down) mods|=1u<<(k-LCTRL);
        else mods&=~(1u<<(k-LCTRL));
    } else if (down) {
        assert(used<ARRAY_SIZE(output));
        output[used++]=k|(mods<<24);
    }
}
#include "../src/naginata_func.c"
#include "../src/behaviors/behavior_naginata.c"
static void key(uint32_t k,bool down) {
    struct zmk_behavior_binding b={k};
    struct zmk_behavior_binding_event ev={now+=10};
    (down?on_keymap_binding_pressed:on_keymap_binding_released)(&b,ev);
}
#define dn(k) key(k,true)
#define up(k) key(k,false)
static void tap(uint32_t k){dn(k);up(k);}
static void check(const uint32_t *keys,unsigned len,int line) {
    if (used!=len || memcmp(output,keys,len*sizeof(*keys))) {
        fprintf(stderr,"line %d: expected %u keys, got",line,len);
        for(unsigned i=0;i<used;i++)fprintf(stderr," %x",output[i]);
        fprintf(stderr,"\n");assert(false);
    }
    used=0;
}
#define expect(...) do { uint32_t seq[]={__VA_ARGS__}; check(seq,ARRAY_SIZE(seq),__LINE__); } while(0)
static void clean(void) {
    assert(!reported_edit && !pressed_keys && !n_pressed_keys && !pending.count && !mods && !kana_down && !bypass_down);
    for (unsigned j=0;j<256;j++) assert(!held[j]);
}
int main(void) {
    behavior_naginata_init(NULL);
    tap(A); expect(R,O);
    // A short overlap is a roll, a long one is a kana chord.
    dn(J);dn(A);up(J);up(A);expect(A,R,O);
    dn(J);dn(A);now+=60;up(J);up(A);expect(Z,E);
    dn(SPACE);tap(F);tap(A);up(SPACE);expect(M,A,S,E);
    dn(J);dn(K);now+=1200;tap(A);tap(D);tap(C);up(K);up(J);
    expect(LA(SEMI),QUESTION,EXCL);
    // Golden key sequences for Sadie's other three opening brackets.
    for(int os=0;os<2;os++) {
        tap(os?F15:F16);
        dn(J);dn(K);
        for(unsigned n=0;n<3;n++) {
            uint32_t trigger[]={W,S,X};
            uint32_t open[]={os?LBKT:LBRC,LPAR,os?X:LA(N9)};
            uint32_t close[]={os?RBKT:RBRC,RPAR,os?C:LA(N0)};
            uint32_t seq[6];unsigned count=0;
            if(os && n!=1)seq[count++]=Z;
            seq[count++]=open[n];
            if(CONFIG_NAGINATA_PAIR_BRACKETS) {
                if(os && n!=1)seq[count++]=Z;
                seq[count++]=close[n];
                if(CONFIG_NAGINATA_CONFIRM_PAIRS)seq[count++]=ENTER;
                seq[count++]=LEFT;
            }
            tap(trigger[n]);check(seq,count,__LINE__);
        }
        up(K);up(J);clean();
    }
    tap(F16);
    dn(K);dn(J);tap(F);up(J);up(K);
#if CONFIG_NAGINATA_PAIR_BRACKETS
#if CONFIG_NAGINATA_CONFIRM_PAIRS
    expect(LBKT,RBKT,ENTER,LEFT);
#else
    expect(LBKT,RBKT,LEFT);
#endif
#else
    expect(LBKT);
#endif
    dn(J);dn(K);up(K);up(J);expect(A,I);
    dn(J);dn(K);up(J);tap(F);up(K);expect(A,I,K,A);
    dn(C);dn(V);tap(H);tap(O);up(C);up(V);expect(LG(C),LG(V));
    dn(D);dn(F);tap(J);tap(M);up(D);up(F);expect(UP,DOWN);
    dn(M);dn(COMMA);tap(Q);tap(S);up(COMMA);up(M);expect(LS(BSLH),LA(N9));
    dn(M);dn(COMMA);tap(A);tap(T);up(M);up(COMMA);
#if CONFIG_NAGINATA_ROMAJI_SYMBOLS
    expect(Z,A,Z,O);
#else
    expect(LS(COMMA),LS(COMMA),M,A,R,U);
#endif
    tap(F15);dn(C);dn(V);tap(H);tap(O);up(V);up(C);expect(LC(C),LC(V));
    dn(J);dn(K);tap(A);up(K);up(J);expect(Z,DOT);
    tap(F16);
    for(uint32_t m=LCTRL;m<=RGUI;m++) {
        if (!(CONFIG_NAGINATA_UNIVERSAL_MODS & (1u<<(m-LCTRL)))) continue;
        dn(m);dn(A);up(m);up(A);expect(A|(1u<<(24+m-LCTRL)));
        tap(A);expect(R,O);clean();
    }
#if CONFIG_NAGINATA_UNIVERSAL_MODS == 255
    dn(J);dn(LGUI);dn(LSHIFT);tap(Z);up(LGUI);tap(SPACE);up(LSHIFT);up(J);
    expect(A,LS(LG(Z)),LS(SPACE));
    dn(LSHIFT);dn(LCTRL);tap(C);up(LSHIFT);tap(V);up(LCTRL);
    expect(LS(LC(C)),LC(V));
    dn(J);dn(K);dn(LGUI);tap(S);up(K);up(LGUI);up(J);expect(LG(S));
    dn(J);mods=MOD_LGUI;up(J);mods=0;assert(!used);
    mods=MOD_RALT;dn(DOT);mods=0;up(DOT);expect(RA(DOT));
#endif
    clean();
    // Exercise every non-editing dictionary chord as real key presses.
    unsigned ordinary=0;
    for(size_t i=0;i<ARRAY_SIZE(ngdickana);i++) {
        const naginata_kanamap *e=&ngdickana[i];
        if(e->shift>=S_DF) continue;
        uint32_t keys[3];unsigned n=0;
        if(e->shift==S_SHFT)keys[n++]=SPACE;
        for(uint32_t k=A;k<=SLASH;k++){
            if(k!=ENTER && (ng_keybit(k)&e->douji)) { assert(n<3); keys[n++]=k; }
        }
        for(unsigned j=0;j<n;j++)dn(keys[j]);
        now+=100;
        if(naginata_flush_work.armed)naginata_flush_work_handler(NULL);
        while(n)up(keys[--n]);
        uint32_t actual[64];unsigned len=used;
        assert(len<=ARRAY_SIZE(actual));
        memcpy(actual,output,len*sizeof(*actual));used=0;
        ng_exec_action(e->action,e->kana);
        if(len!=used || memcmp(actual,output,used*sizeof(*actual)))
            fprintf(stderr,"dict[%zu] %s: ",i,e->kana);
        check(actual,len,__LINE__);clean();ordinary++;
    }
    printf("ordinary=%u custom=%d ",ordinary,CONFIG_NAGINATA_ROMAJI_SYMBOLS);
    // All four editing prefixes, both orders, consecutive actions, both OSes.
    unsigned cases=0;
    const uint32_t pairs[][2]={{D,F},{C,V},{J,K},{M,COMMA}};
    for (int os=0;os<2;os++) {
        tap(os?F16:F15);
        for(unsigned m=S_DF;m<=S_MC;m++) for(int reverse=0;reverse<2;reverse++) {
            uint32_t a=pairs[m-S_DF][reverse],b=pairs[m-S_DF][1-reverse];
            dn(a);assert(!reported_edit);dn(b);assert(reported_edit==m-S_DF+1);
            for(size_t i=0;i<ARRAY_SIZE(ngdickana);i++) {
                const naginata_kanamap *e=&ngdickana[i];
                if(e->shift!=m)continue;
                uint32_t k=A;
                while(k<=SLASH && ng_keybit(k)!=e->douji)k++;
                assert(k<=SLASH);
                now+=300;tap(k);assert(used && !pending.count && reported_edit==m-S_DF+1);
                uint32_t actual[64];unsigned len=used;
                assert(len<=ARRAY_SIZE(actual));
                memcpy(actual,output,len*sizeof(*actual));used=0;
                ng_exec_action(e->action,e->kana);check(actual,len,__LINE__);cases++;
            }
            up(a);assert(!reported_edit);up(b);assert(!used);clean();
        }
    }
    assert(cases==236);
    printf("PASS edits=%u pairs=%d confirm=%d mods=%02x\n",cases,CONFIG_NAGINATA_PAIR_BRACKETS,
           CONFIG_NAGINATA_CONFIRM_PAIRS,CONFIG_NAGINATA_UNIVERSAL_MODS);
}
