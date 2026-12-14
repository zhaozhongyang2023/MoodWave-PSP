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
    samples[0]=999;
    mix_voice(samples,2048);
    assert(samples[0]==999);
}
