// Host harness: compile the actual decoder loop with a counting PCM sink.
#include <stdio.h>
#include <stdlib.h>
static int frames, peak, seeking;
extern int test_seek(int frame);
#define PSP_AUDIO_VOLUME_MAX 32768
typedef int SceUID;
static void sceKernelDelayThread(int n) { (void)n; }
static int sceAudioOutputBlocking(int c,int v,short *p) {
    (void)c; (void)v;
    frames++;
    if (seeking) test_seek(frames);
    for(int i=0;i<2048;i++) if(abs(p[i])>peak) peak=abs(p[i]);
    return 0;
}
#include "sound.c"
int test_seek(int frame) {
    if (frame==10) seek_seconds=10;
    if (frame==12 && elapsed_ms<10000) abort();
    if (frame==15) seek_seconds=-10;
    if (frame==17 && elapsed_ms>1000) abort();
    return 0;
}
int main(int argc,char **argv) {
    seeking=getenv("TEST_SEEK")!=NULL;
    if (argc!=2 || mpg123_init()) return 1;
    FILE *file=fopen(argv[1],"rb");
    mpg123_handle *m=mpg123_new(NULL,NULL);
    if(!file || !m) return 2;
    mpg123_param(m,MPG123_FORCE_RATE,44100,0);
    mpg123_param(m,MPG123_ADD_FLAGS,MPG123_FORCE_STEREO,0);
    mpg123_format_none(m);
    mpg123_format(m,44100,MPG123_STEREO,MPG123_ENC_SIGNED_16);
    if (mpg123_open_fd(m,fileno(file))!=MPG123_OK) return 3;
    int result=decode(-1,file,m,0,NULL,0,0);
    printf("decoded blocks %d peak %d elapsed %d result %d\n",frames,peak,elapsed_ms,result);
    fclose(file);
    mpg123_delete(m);
    return result || !peak || !frames;
}
