#ifndef MW_MIX_H
#define MW_MIX_H
#define VOICE_LIMIT (22050*30)
static unsigned char speech[VOICE_LIMIT];
static volatile int voice_size;
static int voice_at;

static int expand_sample(unsigned char code) {
    unsigned u=255-code;
    int magnitude=(((u&15)*8+132)<<((u>>4)&7))-132;
    return u&128 ? -magnitude : magnitude;
}

// One mono sample per two stereo frames. Never change the device volume.
static void mix_voice(short *pcm,int frames) {
    int n=voice_size;
    if (!n) return;
    for (int i=0;i<frames && voice_at<2*n;i++,voice_at++) {
        int at=voice_at/2, ramp=at<n-at?at:n-at;
        int gain=1000-(ramp<1102 ? 350*ramp/1102 : 350);
        int v=expand_sample(speech[at]);
        for (int j=2*i;j<2*i+2;j++) {
            int sample=pcm[j]*gain/1000+v;
            pcm[j]=sample>32767?32767:sample< -32768?-32768:sample;
        }
    }
    if (voice_at>=2*n) voice_size=0;
}
#endif
