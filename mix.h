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

// At 44.1 kHz, reach -10.5 dB in 100 ms and release over 500 ms.
enum { DUCK_FRAMES = 22050 };
static int duck;

static void reset_voice(void) {
    voice_size=voice_at=duck=0;
}

static void mix_voice(short *pcm,int frames) {
    for (int i=0;i<frames;i++) {
        int v=0;
        if (voice_size) {
            v=expand_sample(speech[voice_at/2]);
            if (++voice_at>=2*voice_size) voice_size=0;
            if (duck<DUCK_FRAMES) duck+=5;
            if (duck>DUCK_FRAMES) duck=DUCK_FRAMES;
        } else if (duck) {
            duck--;
        } else break;
        int gain=1000-700*duck/DUCK_FRAMES;
        for (int j=2*i;j<2*i+2;j++) {
            int sample=pcm[j]*gain/1000+v;
            pcm[j]=sample>32767?32767:sample< -32768?-32768:sample;
        }
    }
}
#endif
