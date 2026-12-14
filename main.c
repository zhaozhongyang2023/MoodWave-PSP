#include <pspkernel.h>
#include <pspdebug.h>
#include <psppower.h>
#include <pspctrl.h>
#include <psphprm.h>
#include "remote.h"
#include <pspdisplay.h>
#include <pspnet_apctl.h>
#include <psputility.h>
#include <pspsdk.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <pspiofilemgr.h>
#include <unistd.h>
#include <setjmp.h>
#include <jpeglib.h>
#include <stdlib.h>
#include "navigation.h"
#include "shelf.h"
#include "ime.h"
#include "motion.h"
#include "notes.h"
#include "sound.h"
#include "resume.h"

PSP_MODULE_INFO("MoodWave PSP", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(512);
PSP_HEAP_SIZE_KB(4096);

static int page,item,pack=-1,entries;
static char query[41],list_id[17];
static int recent;
static char host[16], key[33], revision[17];
static char response[160000+22050*30], frame_id[17], voice_id[17];
static Focus focus = {0, TRANSPORT, 1, 1};
static jmp_buf bad_image;
static struct jpeg_decompress_struct decoder;
static unsigned int screen[272][512] __attribute__((aligned(64)));

static int exit_cb(int a, int b, void *arg) {
    (void)a; (void)b; (void)arg;
    sceKernelExitGame();
    return 0;
}

static volatile int woke;
static int power_event(int slot,int flags,void *arg) {
    (void)slot; (void)arg;
    if (flags & PSP_POWER_CB_RESUME_COMPLETE) woke=1;
    return 0;
}
static int callbacks(SceSize n, void *args) {
    (void)n; (void)args;
    scePowerRegisterCallback(-1,sceKernelCreateCallback("power",power_event,NULL));
    sceKernelRegisterExitCallback(sceKernelCreateCallback("exit", exit_cb, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

static Remote remote, shoulder;
static SceUID remote_lock = -1;

static unsigned remote_ms(void) {
    return (unsigned)(sceKernelGetSystemTimeWide()/1000);
}

static int poll_remote(SceSize size, void *args) {
    (void)size; (void)args;
    for (;;) {
        u32 keys = 0;
        int connected = sceHprmIsRemoteExist() == 1 && sceHprmPeekCurrentKey(&keys) >= 0;
        sceKernelWaitSema(remote_lock,1,NULL);
        SceCtrlData pad={0};
        sceCtrlPeekBufferPositive(&pad,1);
        unsigned lr=0;
        if (pad.Buttons & PSP_CTRL_LTRIGGER) lr|=PSP_HPRM_BACK;
        if (pad.Buttons & PSP_CTRL_RTRIGGER) lr|=PSP_HPRM_FORWARD;
        remote_sample(&shoulder,page!=LIBRARY && !(pad.Buttons&PSP_CTRL_HOLD),lr,remote_ms());
        remote_sample(&remote,connected,keys,remote_ms());
        sceKernelSignalSema(remote_lock,1);
        sceKernelDelayThread(16000);
    }
    return 0;
}

static void start_remote(void) {
    remote_lock = sceKernelCreateSema("remoteKeys",0,1,1,NULL);
    if (remote_lock < 0) return;
    int thread = sceKernelCreateThread("headset",poll_remote,0x19,8192,PSP_THREAD_ATTR_USER,NULL);
    if (thread >= 0) sceKernelStartThread(thread,0,NULL);
}

static unsigned take_remote(int discard) {
    if (remote_lock < 0) return 0;
    sceKernelWaitSema(remote_lock,1,NULL);
    if (discard) {
        remote.count=shoulder.count=0;
        remote.held=shoulder.held=0;
    }
    unsigned key = remote_pop(&remote,remote_ms());
    if (!key) key=remote_pop(&shoulder,remote_ms());
    sceKernelSignalSema(remote_lock,1);
    return key;
}

static unsigned int buttons(void) {
    SceCtrlLatch latch = {0};
    sceCtrlReadLatch(&latch);
    return latch.uiMake;
}

static void background(const char *);
static void caption(int,int,int,const char *);
static void present(void);
static void local_music(void);
static int profile(void) {
    int ids[99], count = 0, selected = 0;
    for (int i = 1; i <= 99; i++)
        if (sceUtilityCheckNetParam(i) == 0) ids[count++] = i;
    if (!count) return -1;
    while (1) {
        netData name = {0};
        sceUtilityGetNetParam(ids[selected], PSP_NETPARAM_NAME, &name);
        background("wifi.jpg");
        caption(20,106,280,name.asString);
        caption(20,145,280,host);
        present();
        unsigned int k;
        do { sceDisplayWaitVblankStart(); k = buttons(); } while (!k);
        if (k & (PSP_CTRL_TRIANGLE|PSP_CTRL_SQUARE)) { local_music(); continue; }
        if (k & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE)) return ids[selected];
        if (k & PSP_CTRL_UP) selected = (selected + count - 1) % count;
        if (k & PSP_CTRL_DOWN) selected = (selected + 1) % count;
    }
}

static void jpeg_failure(j_common_ptr info) {
    (void)info;
    longjmp(bad_image, 1);
}

// Only the display worker animates the published snapshot. Network decoding
// writes to screen, never to either visible frame or the worker's snapshot.
static unsigned int snapshot[272][512] __attribute__((aligned(64)));
static int file_view;
static int showing, compact_view, front, music;
static SceUID view_lock=-1;
static unsigned long long pose_ms, previous_tick, last_input;
static int hub_cue;
static NoteFlow note_flow;

static void draw_snapshot(void) {
    unsigned int (*back)[512]=(unsigned int (*)[512])(front?0x44000000:0x44088000);
    unsigned long long now=sceKernelGetSystemTimeWide()/1000;
    if (previous_tick && now-previous_tick<500) pose_ms+=now-previous_tick;
    int intent=file_view ? (active?1:9) : hub_cue;
    set_cue(event_cue(intent,pose_ms-last_input),pose_ms);
    if (previous_tick) turntable(now-previous_tick);
    previous_tick=now;
    memcpy(back,snapshot,sizeof(snapshot));
    if (showing) animate(back,snapshot,compact_view,pose_ms);
    static unsigned last_pulse;
    static unsigned long long last_frame,block_ms;
    static int block;
    if (block!=played_blocks) { block=played_blocks; block_ms=now; }
    unsigned pulse=note_pulse;
    int strength=pulse==last_pulse ? 0 : (int)(pulse&255u);
    last_pulse=pulse;
    float dt=last_frame && now-last_frame<500 ? (now-last_frame)*.001f : .033f;
    last_frame=now;
    int listening=showing && now-block_ms<350 && notes_visible(active,intent);
    step_notes(&note_flow,dt,listening,strength);
    if (showing && note_flow.fade>0) paint_notes(back,compact_view,&note_flow);
    sceDisplaySetFrameBuf(back,512,PSP_DISPLAY_PIXEL_FORMAT_8888,PSP_DISPLAY_SETBUF_NEXTVSYNC);
    sceDisplayWaitVblankStart();
    front=!front;
}

static int render_worker(SceSize size,void *args) {
    (void)size; (void)args;
    for (;;) {
        sceDisplayWaitVblankStart();
        sceKernelWaitSema(view_lock,1,NULL);
        unsigned interval=(note_flow.fade>0 || active || position>0 || speed>0 || hub_cue || cue==8 || release_shot>=0)?30:180;
        if (showing && sceKernelGetSystemTimeWide()/1000-previous_tick>=interval)
            draw_snapshot();
        sceKernelSignalSema(view_lock,1);
    }
    return 0;
}

static void start_display(void) {
    view_lock=sceKernelCreateSema("radioView",0,1,1,NULL);
    if (view_lock<0) return;
    int tid=sceKernelCreateThread("motion",render_worker,0x1a,16384,
        PSP_THREAD_ATTR_USER|PSP_THREAD_ATTR_VFPU,NULL);
    if (tid>=0) sceKernelStartThread(tid,0,NULL);
}

static void paint_focus(void) {
    if (view_lock>=0) sceKernelWaitSema(view_lock,1,NULL);
    memcpy(snapshot,screen,sizeof(snapshot));
    showing=!page || file_view;
    compact_view=file_view || focus.mini;
    if (music!=active) { previous_tick=0; last_input=pose_ms; }
    active=music;
    if (showing && !file_view) paint_cursor(snapshot,focus);
    draw_snapshot();
    if (view_lock>=0) sceKernelSignalSema(view_lock,1);
}

static int display(unsigned char *data, size_t len) {
    struct jpeg_error_mgr errors;
    decoder.err = jpeg_std_error(&errors);
    errors.error_exit = jpeg_failure;
    if (setjmp(bad_image)) {
        jpeg_destroy_decompress(&decoder);
        return -1;
    }
    jpeg_create_decompress(&decoder);
    jpeg_mem_src(&decoder, data, len);
    jpeg_read_header(&decoder, TRUE);
    if (decoder.image_width != 480 || decoder.image_height != 272) {
        jpeg_destroy_decompress(&decoder);
        return -1;
    }
    decoder.out_color_space = JCS_RGB;
    jpeg_start_decompress(&decoder);
    while (decoder.output_scanline < 272) {
        unsigned char row[480*3], *p = row;
        unsigned int *dst = screen[decoder.output_scanline];
        jpeg_read_scanlines(&decoder, &p, 1);
        for (int x = 0; x < 480; x++, p += 3)
            dst[x] = p[0] | (p[1] << 8) | (p[2] << 16);
    }
    jpeg_finish_decompress(&decoder);
    jpeg_destroy_decompress(&decoder);
    return 0;
}

static void background(const char *name) {
    frame_id[0]=0;
    FILE *file=fopen(name,"rb");
    if (!file) { memset(screen,0,sizeof(screen)); return; }
    size_t n=fread(response,1,sizeof(response),file);
    fclose(file);
    if (display((unsigned char *)response,n)) memset(screen,0,sizeof(screen));
}

static void caption(int x,int y,int right,const char *text) {
    FILE *fp=fopen("glyphs.bin","rb");
    if (!fp) return;
    const unsigned char *s=(const unsigned char *)text;
    while (*s && x+16<=right) {
        unsigned cp=*s++;
        if (cp>=0xc2 && cp<0xe0 && (s[0]&192)==128) {
            cp=((cp&31)<<6)|(s[0]&63); s++;
        } else if (cp>=0xe0 && cp<0xf0 && (s[0]&192)==128 && (s[1]&192)==128) {
            cp=((cp&15)<<12)|((s[0]&63)<<6)|(s[1]&63); s+=2;
        }
        int id=cp>=32 && cp<127 ? cp-32 :
               cp>=0x3000 && cp<0x3100 ? cp-0x3000+95 :
               cp>=0x4e00 && cp<0xa000 ? cp-0x4e00+351 : '?'-32;
        unsigned char pixels[160];
        if (fseek(fp,id*160,SEEK_SET) || fread(pixels,1,160,fp)!=160) break;
        for (int i=0;i<320;i++) {
            int a=(pixels[i/2]>>(i%2?0:4))&15;
            if (a) screen[y+i/16][x+i%16]=0x241e15+0x0d0d0d*a;
        }
        x+=cp<127 ? (strchr("il .:",cp)?6:11) : 16;
    }
    fclose(fp);
}

static void present(void) {
    if (view_lock>=0) sceKernelWaitSema(view_lock,1,NULL);
    showing=0;
    previous_tick=0;
    sceDisplayWaitVblankStart();
    memcpy((void *)0x44000000,screen,sizeof(screen));
    if (front) {
        sceDisplaySetFrameBuf((void *)0x44000000,512,PSP_DISPLAY_PIXEL_FORMAT_8888,PSP_DISPLAY_SETBUF_NEXTVSYNC);
        sceDisplayWaitVblankStart();
        front=0;
    }
    if (view_lock>=0) sceKernelSignalSema(view_lock,1);
}

#define TRACK_LIMIT 4096
static char songs[TRACK_LIMIT][512];
static int count;
static void scan(const char *dir,int depth) {
    int fd=sceIoDopen(dir);
    if (fd<0) return;
    SceIoDirent e;
    while (count<TRACK_LIMIT) {
        memset(&e,0,sizeof(e));
        if (sceIoDread(fd,&e)<=0) break;
        if (e.d_name[0]=='.') continue;
        char path[512];
        if (snprintf(path,sizeof(path),"%s/%s",dir,e.d_name)>=(int)sizeof(path)) continue;
        if (FIO_S_ISDIR(e.d_stat.st_mode)) {
            if (depth<4) scan(path,depth+1);
        } else if (strlen(path)>4 && !strcasecmp(path+strlen(path)-4,".mp3")) {
            strcpy(songs[count++],path);
        }
    }
    sceIoDclose(fd);
}

#include "cover.h"
#include "stick.h"

static void stop_file(void) {
    file_view=0;
    if (current>=0) {
        remember_file(1);
        sound_file("");
        current=-1;
    }
}

static void local_music(void) {
    take_remote(1);
    int old_item=item,old_pack=pack,old_count=entries;
    item=0; pack=-1; offline=1;
    int last=-1;
    for (;;) {
        remember_file(0);
        if (last!=elapsed_ms/1000) {
            stick_view();
            last=elapsed_ms/1000;
        }
        sceDisplayWaitVblankStart();
        unsigned k=buttons(),key=take_remote(0);
        if (k || key) last_input=pose_ms;
        if (stick_key(k)) break;
        if (key || local_end==1) local_remote(key);
        if (key || k) last=-1;
    }
    stop_file();
    offline=0; item=old_item; pack=old_pack; entries=old_count;
    take_remote(1);
}

static void open_library(int src) {
    file_view=0;
    page=LIBRARY; source=src; item=0; pack=-1; entries=0;
    if (!source && current>=0) {
        pack=playing_folder;
        entries=collect(pack);
        for (int i=0;i<entries;i++) if (rows[i]==current) item=i;
    }
    take_remote(1);
}

static void close_library(void) {
    page=item=tab=0; pack=-1; focus.row=TRANSPORT;
    take_remote(1);
}

static int long_start(void) {
    unsigned start=remote_ms();
    SceCtrlData pad;
    do {
        sceDisplayWaitVblankStart();
        sceCtrlPeekBufferPositive(&pad,1);
        if (!(pad.Buttons&PSP_CTRL_START)) return 0;
    } while (remote_ms()-start<480);
    return 1;
}

static void highlight_key(int x,int y) {
    for (int i=-18;i<=18;i++)
        screen[y-13][x+i]=screen[y+13][x+i]=0xffb2d842;
    for (int i=-11;i<=11;i++)
        screen[y+i][x-20]=screen[y+i][x+20]=0xffb2d842;
}

static int keyboard(void) {
    const char *layouts[]={"keys.jpg","english.jpg","digits.jpg"};
    int x=0,y=0,mode=0,choice=0,total=0;
    char syllable[7]="",list[4096]="";
    query[0]=0;
    while (1) {
        const char *keys=key_row(mode,y);
        int count=strlen(keys);
        if (x>=count) x=count-1;
        background(layouts[mode]);
        caption(20,42,465,query);
        caption(17,79,85,syllable);
        if (total) {
            char number[20];
            snprintf(number,sizeof(number),"%d/%d",choice/5+1,(total+4)/5);
            caption(397,79,466,number);
            for (int i=0;i<5 && choice/5*5+i<total;i++) {
                char glyph[4]={0};
                memcpy(glyph,list+3*(choice/5*5+i),3);
                caption(103+i*65,79,130+i*65,glyph);
                if (i==choice%5) highlight_key(111+i*65,89);
            }
        }
        highlight_key(key_center(x,count),127+y*31);
        present();
        unsigned k;
        do { sceDisplayWaitVblankStart(); k=buttons(); } while (!k);
        if (k&PSP_CTRL_CROSS) { query[0]=0; return 0; }
        if (k&PSP_CTRL_START && query[0] && !syllable[0]) return 1;
        int rows=mode==2?2:3;
        if (k&PSP_CTRL_LEFT) x=(x+count-1)%count;
        if (k&PSP_CTRL_RIGHT) x=(x+1)%count;
        if (k&PSP_CTRL_UP) y=(y+rows-1)%rows;
        if (k&PSP_CTRL_DOWN) y=(y+1)%rows;
        if (k&PSP_CTRL_SELECT) { mode=(mode+1)%3; x=y=0; syllable[0]=0; total=0; }
        if (total && k&PSP_CTRL_RTRIGGER) choice=(choice+1)%total;
        if (total && k&PSP_CTRL_LTRIGGER) choice=(choice+total-1)%total;
        if (total && k&PSP_CTRL_TRIANGLE && strlen(query)<=37) {
            strncat(query,list+3*choice,3);
            syllable[0]=0; total=0;
        }
        if (k&(PSP_CTRL_CIRCLE|PSP_CTRL_SQUARE)) {
            char c=keys[x%count];
            if (k&PSP_CTRL_SQUARE) erase_last(syllable[0]?syllable:query);
            else if (!mode && c>='A' && c<='Z') {
                size_t n=strlen(syllable);
                if (n<6) { syllable[n]=c; syllable[n+1]=0; }
            } else if (!syllable[0] && strlen(query)<40) {
                size_t n=strlen(query);
                query[n]=c; query[n+1]=0;
            }
            total=candidates(syllable,list);
            choice=0;
        }
    }
}

static int exchange(int fd, const char *action) {
    char request[768], encoded[81];
    query_hex(query,encoded);
    int size = snprintf(request, sizeof(request),
        "%s /%s HTTP/1.0\r\nHost: %s:8789\r\nX-PSP: %s\r\nX-Action: %s\r\nX-State: %s\r\nX-Output: %s\r\nX-UI: 8\r\nX-Source: %d\r\nX-Arm: %d\r\nX-List: %s\r\nX-Page: %d\r\nX-Pack: %d\r\nX-Index: %d\r\nX-Portrait: %d\r\nX-Query-Hex: %s\r\nX-Elapsed: %d\r\nX-Frame: %s\r\nX-Events: 1\r\nX-Poses: 1\r\nX-Voice: %s\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
        action ? "POST" : "GET", focus.mini ? "mini" : "full", host, key, action ? action : "", revision, sound_status(),source,arm_ready,list_id,page,pack,item,ready?SHOTS:0,encoded,current<0 && played_blocks>=44?elapsed_ms:-1,frame_id,voice_id);
    if (size<0 || size>=(int)sizeof(request)) return -2;
    if (send(fd, request, size, 0) != size) return -2;
    int used = 0;
    while (used < (int)sizeof(response)-1) {
        int n = recv(fd, response + used, sizeof(response)-1-used, 0);
        if (n < 0) return -3;
        if (!n) break;
        used += n;
    }
    response[used] = 0;
    char *payload = strstr(response, "\r\n\r\n");
    char *stamp = strstr(response, "\r\nX-State: ");
    if (!payload || !stamp || strncmp(response, "HTTP/1.0 200 ", 13)) return -4;
    payload[2]=0;
    payload += 4;
    int bytes=0,length=0;
    char event[17]={0};
    char *field=strstr(response,"\r\nX-Bytes: ");
    if (field) sscanf(field,"\r\nX-Bytes: %d",&bytes);
    field=strstr(response,"\r\nContent-Length: ");
    if (!field || sscanf(field,"\r\nContent-Length: %d",&length)!=1 ||
        length!=used-(payload-response) || bytes<0 || bytes>length || bytes>22050*30) return -4;
    used-=bytes;
    field=strstr(response,"\r\nX-Voice: ");
    if (field) sscanf(field,"\r\nX-Voice: %16[0-9a-f]",event);
    char incoming[17]={0};
    char *tag=strstr(response,"\r\nX-Frame: ");
    if (tag) sscanf(tag,"\r\nX-Frame: %16[0-9a-f]",incoming);
    if (payload==response+used) {
        if (!incoming[0] || strcmp(frame_id,incoming)) return -5;
    } else {
        frame_id[0]=0;
        if (display((unsigned char *)payload, used - (payload-response))) return -5;
        strcpy(frame_id,incoming);
    }
    if (sscanf(stamp, "\r\nX-State: %16[0-9a-f]", revision) != 1) return -6;
    char *num=strstr(response,"\r\nX-Count: ");
    if (num) sscanf(num,"\r\nX-Count: %d",&entries);
    char *history=strstr(response,"\r\nX-Recent: ");
    if (history) sscanf(history,"\r\nX-Recent: %d",&recent);
    char *list=strstr(response,"\r\nX-List: ");
    list_id[0]=0;
    if (list) sscanf(list,"\r\nX-List: %16[0-9a-f]",list_id);
    music=strstr(response,"\r\nX-Active: 1\r\n")!=NULL;
    char *resume=strstr(response,"\r\nX-Resume: ");
    if (resume) sscanf(resume,"\r\nX-Resume: %d",&resume_at);
    if (action && (!strcmp(action,"listenrow") || !strcmp(action,"pick")) &&
        strstr(response,"\r\nX-Selected: 1\r\n")) stop_file();
    field=strstr(response,"\r\nX-Cue: ");
    hub_cue=music?1:0;
    if (field) sscanf(field,"\r\nX-Cue: %d",&hub_cue);
    if (hub_cue<0 || hub_cue>12 || hub_cue==8) hub_cue=0;
    if (page==LIBRARY && source==STICK) stick_view();
    else paint_focus();
    if (current<0) sound_update(strstr(response, "\r\nX-Music: 1\r\n") ? revision : "");
    if (current<0 && strcmp(event,voice_id)) {
        sound_voice(response+used,bytes);
        if (!event[0] || bytes) strcpy(voice_id,event);
    }
    return 0;
}

int connect_hub(void) {
    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    address.sin_port = htons(8789);
    address.sin_addr.s_addr = inet_addr(host);
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int timeout = 6000000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    if (connect(fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static int frame(const char *action) {
    int fd = connect_hub();
    if (fd < 0) return -1;
    // Limit the cost of a stalled screen without changing stream timeouts.
    int timeout=action?6000000:2500000;
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
    int result = exchange(fd, action);
    close(fd);
    return result;
}

static int fail(const char *message, int code) {
    pspDebugScreenClear();
    pspDebugScreenPrintf("\n MoodWave: %s (%08x)\n HOME: Exit    Square: MUSIC", message, code);
    for (;;) {
        sceDisplayWaitVblankStart();
        if (buttons()&PSP_CTRL_SQUARE) {
            local_music();
            pspDebugScreenClear();
            pspDebugScreenPrintf("  HOME: Exit    Square: MUSIC");
        }
    }
    return 1;
}

static void toggle_output(void) {
    if (sound_toggle() < 0) {
        caption(20, 78, 460, "声音已切换，设置未保存");
        present();
        sceKernelDelayThread(1200000);
    }
}

#include "pairing.h"
static int request_pair(const char *digits) {
    if (!pair_address(digits,host)) return 0;
    int fd=connect_hub();
    if (fd<0) return 0;
    char req[160],reply[1024];
    int n=snprintf(req,sizeof(req),"POST /pair HTTP/1.0\r\nHost: %s:8789\r\nX-Code: %s\r\nContent-Length: 0\r\n\r\n",host,digits+12);
    int used=0;
    if (send(fd,req,n,0)==n) {
        while (used<1023) {
            int got=recv(fd,reply+used,1023-used,0);
            if (got<=0) break;
            used+=got;
        }
    }
    close(fd);
    reply[used]=0;
    return accept_pair(reply,host,key);
}

static void setup_hub(void) {
    char digits[]="192168001001000000";
    int cursor=8,error=0;
    for (;;) {
        background("wifi.jpg");
        for (int y=54;y<260;y++) for (int x=0;x<287;x++) screen[y][x]=0x241e15;
        caption(20,60,285,"连接你的 Hub");
        caption(20,90,285,"地址");
        caption(20,128,285,"配对码");
        for (int i=0;i<18;i++) {
            int x=i<12?85+i*12+i/3*8:85+(i-12)*18,y=i<12?90:128;
            if (cursor==i) for (int a=-3;a<23;a++) for (int b=-1;b<12;b++) screen[y+a][x+b]=0x675326;
            char digit[]={digits[i],0};
            caption(x,y,x+17,digit);
            if (i<11 && i%3==2) caption(x+12,y,x+29,".");
        }
        caption(20,166,285,error?"未配对，检查地址和新配对码":"左右选位  上下调整");
        caption(20,200,285,"圆圈键连接  方块键听本地");
        caption(20,231,285,"MoodWave PSP  1.0");
        present();
        unsigned k;
        do { sceDisplayWaitVblankStart(); k=buttons(); } while (!k);
        error=0;
        if (k&PSP_CTRL_SQUARE) local_music();
        if (k&PSP_CTRL_LEFT) cursor=(cursor+17)%18;
        if (k&PSP_CTRL_RIGHT) cursor=(cursor+1)%18;
        if (k&(PSP_CTRL_UP|PSP_CTRL_DOWN))
            digits[cursor]='0'+(digits[cursor]-'0'+(k&PSP_CTRL_UP?1:9))%10;
        if (k&PSP_CTRL_CIRCLE) {
            if (request_pair(digits)) return;
            error=1;
        }
    }
}

int main(void) {
    pspDebugScreenInit();
    sceKernelStartThread(sceKernelCreateThread("callbacks", callbacks, 0x11, 4096, PSP_THREAD_ATTR_USER, NULL), 0, NULL);
    if (sound_start(host,key)<0) { pspDebugScreenPrintf("Audio init failed"); return 1; }
    start_remote();
    load_motion();
    start_display();
    FILE *cfg = fopen("hub.cfg", "r");
    int paired=cfg && fscanf(cfg,"%15[0-9.] %32[0-9a-f]",host,key)==2 && strlen(key)==32;
    if (cfg) fclose(cfg);
    SceCtrlData pad={0};
    sceCtrlPeekBufferPositive(&pad,1);
    if (pad.Buttons&PSP_CTRL_SELECT) paired=0;
    if (!paired) strcpy(host,"Hub  /  1.0");
    int common = sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON);
    int inet = sceUtilityLoadNetModule(PSP_NET_MODULE_INET);
    // A module may already be resident. Keep working firmware configurations usable.
    int result = pspSdkInetInit();
    if (result) {
        if (common < 0) return fail("Network COMMON", common);
        if (inet < 0) return fail("Network INET", inet);
        return fail("Network init", result);
    }

    int id = profile();
    if (id < 0) { local_music(); return 0; }
    background("wifi.jpg");
    caption(20,106,280,"正在连接…");
    present();
    result = sceNetApctlConnect(id);
    if (result) return fail("Wi-Fi", result);
    int state = 0;
    for (int i = 0; i < 300 && state != 4; i++) {
        sceKernelDelayThread(100000);
        if (buttons()&PSP_CTRL_SQUARE) local_music();
        result = sceNetApctlGetState(&state);
        if (result) return fail("Wi-Fi state", result);
    }
    if (state != 4) return fail("Wi-Fi timeout", state);
    if (!paired) setup_hub();

    buttons();
    take_remote(1);
    int failures=0;
    const char *action = NULL;
    while (1) {
        if (woke) {
            woke=0;
            last_input=pose_ms;
            hub_cue=0;
            wake_terminal(&action,revision,frame_id,current>=0,id);
        }
        remember_file(0);
        if (action && (!strcmp(action,"radio") || !strcmp(action,"search") || !strcmp(action,"game")))
            stop_file();
        if (page==LIBRARY && (source==STICK || !source) && current>=0 && !action) {
            stick_view();
            result=0;
        } else result = frame(action);
        if (!result) failures=0;
        else if (++failures==1 && frame_id[0] && current<0 && !action) {
            // Never retry a mutation or throw away the playing stream on one lost frame.
            sceKernelDelayThread(80000);
            continue;
        }
        if (result && current>=0) {
            open_library(STICK);
            pack=playing_folder;
            file_view=1;
            action=NULL;
            continue;
        }
        if (result && page==LIBRARY && source==STICK) {
            local_music();
            close_library();
            action=NULL;
            continue;
        }
        if (!result && action && (!strcmp(action,"radio") || !strcmp(action,"game") || !strcmp(action,"search"))) {
            page=!strcmp(action,"search")?4:0; item=tab=0; pack=-1; query[0]=0; focus.row=TRANSPORT;
            action=NULL;
            continue;
        }
        action = NULL;
        if (result) {
            hub_cue=0;
            voice_id[0]=0;
            sound_update("");
            int wifi=0;
            if (sceNetApctlGetState(&wifi)==0 && wifi==0) sceNetApctlConnect(id);
            revision[0] = 0;
            background("wifi.jpg");
            caption(20,104,280,"正在重新连接电台");
            caption(20,144,280,"按三角键听本地音乐");
            present();
        }
        for (int i = 0; i < (result ? 120 : 42); i++) {
            sceDisplayWaitVblankStart();
            if (woke) break;
            unsigned int k = buttons();
            if (k) last_input=pose_ms;
            if (current>=0 && local_end==1) { advance_file(1); break; }
            if (!result && page==LIBRARY) {
                unsigned key=take_remote(0);
                if (key) {
                    if (current>=0) local_remote(key);
                    else action=remote_action(key);
                    break;
                }
                if (!k) continue;
                if (k&(PSP_CTRL_LTRIGGER|PSP_CTRL_RTRIGGER)) {
                    open_library((source+(k&PSP_CTRL_LTRIGGER?5:1))%SOURCES);
                } else if (file_view) {
                    stick_key(k);
                } else if (k&PSP_CTRL_TRIANGLE) {
                    int favorites=source==LIKES;
                    open_library(STICK);
                    if (favorites) pack=1;
                }
                else if (k&PSP_CTRL_START) {
                    if (current>=0) local_pause=!local_pause;
                    else action="toggle";
                } else if (k&PSP_CTRL_CROSS && (source!=STICK || pack>=0)) {
                    if (current>=0) { source=STICK; file_view=1; }
                    else close_library();
                } else if (!source && current>=0) {
                    stick_key(k);
                } else if (source==STICK) {
                    if (stick_key(k)) {
                        stop_file();
                        close_library();
                    }
                } else if (k&PSP_CTRL_SELECT && pack>=0) {
                    item=pack; pack=-1;
                } else if (k&(PSP_CTRL_UP|PSP_CTRL_DOWN|PSP_CTRL_LEFT|PSP_CTRL_RIGHT)) {
                    item=list_move(item,entries,k&PSP_CTRL_UP?-1:k&PSP_CTRL_DOWN?1:k&PSP_CTRL_LEFT?-4:4);
                } else if (entries && k&PSP_CTRL_CIRCLE) {
                    if (source>=1 && source<=3 && pack<0) { pack=item; item=resume_at; }
                    else action="listenrow";
                } else if (k&PSP_CTRL_SQUARE) {
                    if (source==LIKES && !entries) { open_library(STICK); pack=1; }
                    else if (entries && (source==0 || source==LIKES || pack>=0)) action="rowheart";
                }
                break;
            }
            if (result && k&PSP_CTRL_SQUARE) { local_music(); break; }
            if (page==4 && k&PSP_CTRL_TRIANGLE) {
                page=item=tab=0; focus.row=TRANSPORT; break;
            }
            if (k & PSP_CTRL_TRIANGLE) {
                if (result) local_music(); else open_library(STICK);
                break;
            }
            if (!result && k&PSP_CTRL_START) {
                if (long_start()) open_library(0);
                else action="toggle";
                break;
            }
            if (!result && page==1 && k&PSP_CTRL_SQUARE) {
                item=0;
                if (keyboard()) action="search";
                take_remote(1);
                break;
            }
            if (page==4 && k&PSP_CTRL_SQUARE) {
                if (entries) action="heart";
                break;
            }
            if (k & PSP_CTRL_SQUARE) { toggle_output(); break; }
            if (k & PSP_CTRL_SELECT) {
                page=item=tab=0; pack=-1;
                focus.row = VIEW;
                confirm_focus(&focus);
                break;
            }
            action = remote_action(take_remote(result || !revision[0]));
            if (action) break;
            if (!revision[0] || !k) continue;
            if (page) {
                if (k&PSP_CTRL_CROSS) {
                    if (page==4) close_library();
                    else if (pack>=0) { item=pack; pack=-1; }
                    else { page=item=0; focus.row=TABS; }
                } else if (k&(PSP_CTRL_UP|PSP_CTRL_DOWN|PSP_CTRL_LEFT|PSP_CTRL_RIGHT)) {
                    int step=k&PSP_CTRL_UP?-1:k&PSP_CTRL_DOWN?1:k&PSP_CTRL_LEFT?-5:5;
                    if (page==1) {
                        if (!item) item=step<0?6:(recent && step==1?1:4);
                        else if (step==5 && item<=3) item+=3;
                        else if (step==-5 && item>=4) item=item-3<=recent?item-3:0;
                        else if (step==1) item=item==6 || item==recent?0:item+1;
                        else if (step==-1) item=item==4?0:item-1;
                    } else if (entries>0) item=(item+step+entries*5)%entries;
                } else if (k&PSP_CTRL_CIRCLE) {
                    if (page==1) {
                        if (item || keyboard()) action="search";
                        take_remote(1);
                    } else if (page==4) {
                        if (entries) action="pick";
                    } else if (page==2) {
                        if (pack<0) { pack=item; item=0; }
                        else action="game";
                    } else if (item==0) toggle_output();
                    else if (item==1) { page=item=tab=0; focus.mini=1; focus.row=TRANSPORT; }
                    else if (item==2) action="radio";
                }
                break;
            }
            if (k & PSP_CTRL_UP) move_focus(&focus, 0, -1);
            else if (k & PSP_CTRL_DOWN) move_focus(&focus, 0, 1);
            else if (k & PSP_CTRL_LEFT) move_focus(&focus, -1, 0);
            else if (k & PSP_CTRL_RIGHT) move_focus(&focus, 1, 0);
            else if (k & PSP_CTRL_CROSS) action="favorite";
            else if (k & PSP_CTRL_CIRCLE) {
                if (focus.row==TABS) {
                    if (tab==3) { open_library(0); break; }
                    page=tab==4?3:tab; item=0; pack=-1;
                    if (!page) action="radio";
                } else action = confirm_focus(&focus);
                break;
            }


            if (action) break;
            if (k) paint_focus();
        }
    }
}
