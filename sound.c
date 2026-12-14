#ifndef HOST_TEST
#include <pspkernel.h>
#include <pspaudio.h>
#include "output_pref.h"
#endif
#include <mpg123.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>

#include "sound.h"
#include "notes.h"
#include "mix.h"

#define FRAMES 1024
static short pcm[2][FRAMES * 2] __attribute__((aligned(64)));
static const char *host, *key;
static char state[17];
static int channel, buffer_id, enabled;
static volatile unsigned generation;
static volatile int seek_seconds;
static volatile int streaming, failed;
static SceUID lock;
static char filename[512];
volatile int played_blocks;
volatile int local_pause, local_end, elapsed_ms;


volatile unsigned note_pulse;
static NoteMeter meter;

static int output(void) {
    int strength=note_accent(&meter,pcm[buffer_id]);
    // Publish serial and strength together to the display worker.
    if (strength) note_pulse=((note_pulse+256u)&~255u)|(unsigned)strength;
#ifndef HOST_TEST
    sceKernelWaitSema(lock,1,NULL);
    mix_voice(pcm[buffer_id],FRAMES);
    sceKernelSignalSema(lock,1);
#endif
    int result = sceAudioOutputBlocking(channel, PSP_AUDIO_VOLUME_MAX, pcm[buffer_id]);
    buffer_id ^= 1;
    return result;
}

static int decode(int, FILE *, mpg123_handle *, unsigned, char *, int, int);

static int feed_audio(int fd, mpg123_handle *decoder, const char *stamp, unsigned serial) {
    char request[256], buf[4096];
    int n = snprintf(request, sizeof(request), "GET /listen HTTP/1.0\r\nHost: %s:8789\r\nX-PSP: %s\r\nX-State: %s\r\n\r\n", host, key, stamp);
    if (send(fd, request, n, 0) != n) return -1;
    int used = 0;
    char *body = NULL;
    while (!body && used < (int)sizeof(buf)-1 && serial == generation) {
        n = recv(fd, buf+used, sizeof(buf)-1-used, 0);
        if (n <= 0) return -1;
        used += n;
        buf[used] = 0;
        body = strstr(buf, "\r\n\r\n");
    }
    if (!body || strncmp(buf, "HTTP/1.0 200 ", 13)) return -1;
    char *offset = strstr(buf, "\r\nX-Start: ");
    int start = 0;
    if (offset) sscanf(offset, "\r\nX-Start: %d", &start);
    body += 4;
    n = used - (body-buf);
    return decode(fd, NULL, decoder, serial, body, n, start);
}

static int decode(int fd, FILE *file, mpg123_handle *decoder, unsigned serial,
                  char *body, int n, int start) {
    char buf[4096];
    meter=(NoteMeter){0};
    unsigned blocks = 0;
    size_t filled = 0;
    while (serial == generation) {
        if (file && seek_seconds) {
            int delta=seek_seconds;
            seek_seconds=0;
            off_t target=mpg123_tell(decoder)+44100*delta;
            off_t length=mpg123_length(decoder);
            if (length>0 && target>=length) target=length-44100;
            off_t at=mpg123_seek(decoder,target<0?0:target,SEEK_SET);
            if (at>=0) {
                elapsed_ms=start=(int)(at*1000LL/44100);
                filled=blocks=0;
            }
        }
        if (file && local_pause) { sceKernelDelayThread(20000); continue; }
        if (n > 0 && mpg123_feed(decoder, (unsigned char *)body, n) != MPG123_OK) return -1;
        while (serial == generation) {
            size_t got = 0;
            int status = mpg123_read(decoder, (char *)pcm[buffer_id]+filled, sizeof(pcm[0])-filled, &got);
            filled += got;
            if (filled == sizeof(pcm[0])) {
                if (serial != generation) return 0;
                if (output() < 0) return -1;
                if (serial != generation) return 0;
                elapsed_ms = start + (int)(++blocks * 1024000ULL / 44100);
                played_blocks++;
                streaming = 1;
                failed = 0;
                filled = 0;
            }
            if (file && status==MPG123_DONE) {
                if (filled) {
                    memset((char *)pcm[buffer_id]+filled,0,sizeof(pcm[0])-filled);
                    output();
                }
                return blocks || filled ? 0 : -1;
            }
            if (file || status == MPG123_NEED_MORE) {
                if (status==MPG123_OK || status==MPG123_NEW_FORMAT || status==MPG123_NEED_MORE) break;
            }
            if (status != MPG123_OK && status != MPG123_NEW_FORMAT) return -1;
        }
        if (serial != generation) break;
        body = buf;
        if (file) continue;
        n = recv(fd, buf, sizeof(buf), 0);
        if (n <= 0) return -1;
    }
    return 0;
}

#ifndef HOST_TEST
static int worker(SceSize size, void *args) {
    (void)size; (void)args;
    for (;;) {
        char stamp[17];
        sceKernelWaitSema(lock, 1, NULL);
        unsigned serial = generation;
        memcpy(stamp, state, sizeof(stamp));
        char path[512];
        strcpy(path, filename);
        int play = path[0] || (enabled && stamp[0]);
        sceKernelSignalSema(lock, 1);
        if (!play) { sceKernelDelayThread(30000); continue; }
        int fd = path[0] ? -1 : connect_hub();
        FILE *file = path[0] ? fopen(path, "rb") : NULL;
        int status = -1;
        mpg123_handle *decoder = mpg123_new(NULL, NULL);
        if ((fd >= 0 || file) && decoder &&
            mpg123_param(decoder, MPG123_FORCE_RATE, 44100, 0) == MPG123_OK &&
            mpg123_param(decoder, MPG123_ADD_FLAGS, MPG123_FORCE_STEREO, 0) == MPG123_OK && mpg123_format_none(decoder) == MPG123_OK &&
            mpg123_format(decoder, 44100, MPG123_STEREO, MPG123_ENC_SIGNED_16) == MPG123_OK &&
            (file ? mpg123_open_fd(decoder,fileno(file)) : mpg123_open_feed(decoder)) == MPG123_OK)
            status = file ? decode(-1,file,decoder,serial,NULL,0,0) : feed_audio(fd, decoder, stamp, serial);
        if (file) fclose(file);
        if (decoder) mpg123_delete(decoder);
        if (fd >= 0) close(fd);
        streaming = 0;
        if (path[0]) {
            sceKernelWaitSema(lock, 1, NULL);
            if (serial == generation) {
                filename[0] = 0;
                local_end = status ? -1 : 1;
            }
            sceKernelSignalSema(lock, 1);
            continue;
        }
        if (serial == generation) {
            failed = 1;
            for (int i=0; i<60 && serial==generation; i++) sceKernelDelayThread(50000);
        }
    }
    return 0;
}

int sound_start(const char *address, const char *secret) {
    enabled = output_load();
    host = address;
    key = secret;
    channel = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, FRAMES, PSP_AUDIO_FORMAT_STEREO);
    if (channel < 0 || mpg123_init() != MPG123_OK) return -1;
    lock = sceKernelCreateSema("audioState", 0, 1, 1, NULL);
    if (lock < 0) return -1;
    int thread = sceKernelCreateThread("audio", worker, 0x18, 256*1024, PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU, NULL);
    return thread < 0 ? -1 : sceKernelStartThread(thread, 0, NULL);
}

void sound_voice(const char *data,int size) {
    sceKernelWaitSema(lock,1,NULL);
    voice_size=voice_at=0;
    if (data && size>0 && size<=VOICE_LIMIT && enabled && !filename[0]) {
        memcpy(speech,data,size);
        voice_size=size;
    }
    sceKernelSignalSema(lock,1);
}

void sound_update(const char *stamp) {
    if (!strcmp(stamp, state)) return;
    sceKernelWaitSema(lock, 1, NULL);
    strcpy(state, stamp);
    played_blocks=streaming=elapsed_ms=0;
    reset_voice();
    failed = 0;
    generation++;
    sceKernelSignalSema(lock, 1);
}

int sound_toggle(void) {
    sceKernelWaitSema(lock, 1, NULL);
    enabled = !enabled;
    streaming=0;
    reset_voice();
    failed = 0;
    generation++;
    sceKernelSignalSema(lock, 1);
    return output_save(enabled);
}

const char *sound_status(void) {
    if (!enabled) return "off";
    if (!state[0]) return "wait";
    if (failed) return "retry";
    return streaming ? "on" : "buffer";
}

void sound_seek(int seconds) { seek_seconds=seconds; }

void sound_file(const char *path) {
    sceKernelWaitSema(lock, 1, NULL);
    snprintf(filename, sizeof(filename), "%s", path);
    state[0] = 0;
    reset_voice();
    played_blocks=0;
    seek_seconds = local_pause = local_end = elapsed_ms = 0;
    generation++;
    sceKernelSignalSema(lock, 1);
}

#endif
