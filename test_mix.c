#include <assert.h>
#include <string.h>
#include "mix.h"
int main(void) {
    short samples[4096];
    for (int i=0;i<4096;i++) samples[i]=10000;
    memset(speech,255,4000);
    voice_size=4000;
    mix_voice(samples,2048);
    assert(samples[0]==10000 && samples[4000]<7000);
    speech[1024]=128;
    mix_voice(samples,2048);
    assert(samples[0]==32767);
    mix_voice(samples,2048);
    mix_voice(samples,2048);
    assert(!voice_size);
    short stereo[2];
    for (int i=0;i<22050;i++) {
        stereo[0]=10000; stereo[1]=-10000;
        mix_voice(stereo,1);
        assert(stereo[0]==-stereo[1]);
        if (i==0) assert(stereo[0]>=3000 && stereo[0]<3100);
        if (i==11025) assert(stereo[0]>=6500 && stereo[0]<6600);
    }
    assert(stereo[0]==10000);
    voice_at=0;
    voice_size=4000;
    memset(speech,255,4000);
    for (int i=0;i<4410;i++) {
        stereo[0]=stereo[1]=10000;
        mix_voice(stereo,1);
    }
    assert(stereo[0]==3000 && stereo[1]==3000);
    reset_voice();
    samples[0]=999;
    mix_voice(samples,2048);
    assert(samples[0]==999);
}
