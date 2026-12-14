#ifndef MW_REMOTE_H
#define MW_REMOTE_H
#include <stddef.h>

// The SDK reports levels, so require release before accepting a new press.
// A short queue preserves taps made while the Hub is sending a frame.
typedef struct {
    unsigned key[4], time[4];
    int armed, count;
    unsigned held, since;
} Remote;

enum { REWIND_10=256, FORWARD_10=512 };

static void remote_sample(Remote *r, int connected, unsigned keys, unsigned ms) {
    if (!connected || (keys & PSP_HPRM_HOLD)) {
        r->armed = r->count = r->held = 0;
        return;
    }
    keys &= PSP_HPRM_PLAYPAUSE | PSP_HPRM_BACK | PSP_HPRM_FORWARD;
    unsigned event=0;
    if (!keys) {
        r->armed=1;
        event=r->held;
        r->held=0;
    } else if (r->armed) {
        r->armed=0;
        if (keys & (keys-1)) return;
        if (keys==PSP_HPRM_PLAYPAUSE) event=keys;
        else { r->held=keys; r->since=ms; }
    } else if (keys!=r->held) {
        r->held=0;
    } else if (ms-r->since>=550) {
        event=keys==PSP_HPRM_BACK ? REWIND_10 : FORWARD_10;
        r->held=0;
    }
    if (!event || r->count==4) return;
    r->key[r->count]=event;
    r->time[r->count++]=ms;
}

static unsigned remote_pop(Remote *r, unsigned ms) {
    while (r->count) {
        unsigned key = r->key[0], age = ms-r->time[0];
        r->count--;
        for (int i=0; i<r->count; i++) {
            r->key[i] = r->key[i+1];
            r->time[i] = r->time[i+1];
        }
        if (age <= 1500) return key;
    }
    return 0;
}

static const char *remote_action(unsigned key) {
    if (key == REWIND_10) return "rewind";
    if (key == FORWARD_10) return "forward";
    if (key == PSP_HPRM_PLAYPAUSE) return "toggle";
    if (key == PSP_HPRM_BACK) return "prev";
    if (key == PSP_HPRM_FORWARD) return "next";
    return NULL;
}
#endif
