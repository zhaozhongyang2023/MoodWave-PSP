#include <assert.h>
#include <string.h>
// Mirror psphprm.h for native host tests.
enum { PSP_HPRM_PLAYPAUSE=1, PSP_HPRM_FORWARD=4, PSP_HPRM_BACK=8, PSP_HPRM_HOLD=128 };
#include "remote.h"

int main(void) {
    Remote r={0};
    remote_sample(&r,1,1,0);
    assert(!remote_pop(&r,0));
    remote_sample(&r,1,0,10);
    for (int i=20;i<1000;i+=10) remote_sample(&r,1,1,i);
    assert(!strcmp(remote_action(remote_pop(&r,1000)),"toggle"));
    assert(!remote_pop(&r,1000));
    remote_sample(&r,1,0,1010);
    remote_sample(&r,1,4,1020);
    remote_sample(&r,1,0,1040);
    remote_sample(&r,1,8,1060);
    remote_sample(&r,1,0,1100);
    assert(!strcmp(remote_action(remote_pop(&r,1200)),"next"));
    assert(!strcmp(remote_action(remote_pop(&r,1200)),"prev"));
    for (unsigned mask=16;mask<=32;mask*=2) {
        remote_sample(&r,1,mask,1300);
        assert(!remote_pop(&r,1300));
    }
    remote_sample(&r,1,1,1400);
    remote_sample(&r,1,129,1410);
    remote_sample(&r,1,1,1420);
    assert(!remote_pop(&r,1430));
    remote_sample(&r,1,0,1500);
    remote_sample(&r,1,8,1510);
    remote_sample(&r,0,0,1520);
    remote_sample(&r,1,8,1530);
    assert(!remote_pop(&r,1540));
    remote_sample(&r,1,0,1600);
    remote_sample(&r,1,4,1610);
    remote_sample(&r,1,0,1620);
    assert(!remote_pop(&r,3200));
    for (int i=0;i<2;i++) {
        unsigned start=4000+i*3000;
        for (int j=0;j<1500;j+=10) remote_sample(&r,1,i?4:8,start+j);
        remote_sample(&r,1,0,start+1500);
        assert(!strcmp(remote_action(remote_pop(&r,start+1510)),i?"forward":"rewind"));
        assert(!remote_pop(&r,start+1510));
    }
    assert(!remote_action(0));
}
