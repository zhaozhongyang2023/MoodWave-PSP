#include <stdlib.h>
#include <assert.h>
#include <unistd.h>
#include "shelf.h"
enum {PSP_CTRL_CIRCLE=1, PSP_CTRL_CROSS=2, PSP_CTRL_TRIANGLE=4, PSP_CTRL_SQUARE=8,
    PSP_CTRL_UP=16, PSP_CTRL_DOWN=32, PSP_CTRL_LEFT=64, PSP_CTRL_RIGHT=128, PSP_CTRL_START=256,
    PSP_CTRL_SELECT=512, PSP_HPRM_FORWARD,PSP_HPRM_BACK,PSP_HPRM_PLAYPAUSE,REWIND_10,FORWARD_10};
static int played_blocks, count=3,pack=-1,item,entries,elapsed_ms,music,local_pause,local_end,file_view;
static unsigned screen[272][512],cover_pixels[144][144];
#define TRACK_LIMIT 4096
static char songs[TRACK_LIMIT][512]={"ms0:/MUSIC/A-X.mp3","ms0:/MUSIC/Jazz/B-Y.mp3","ms0:/MUSIC/Jazz/C-Z.mp3"};
static void scan(const char *dir,int depth) { assert(!strcmp(dir,"ms0:/MUSIC") && depth==0); count=3; }
static void sound_file(const char *p) { assert(p && *p); played_blocks=elapsed_ms=0; local_end=local_pause=0; }
static void sound_seek(int n) { elapsed_ms+=1000*n; }
static void background(const char *s) { assert(*s); }
static void caption(int x,int y,int r,const char *s) { assert(x>=0 && r<=480 && y+20<=272 && s); }
static int local_cover(const char *p,int paste) { assert(p && paste>=0); return 0; }
static void present(void) {}
static void paint_focus(void) {}
#include "stick.h"
int main(void) {
    char dir[]="/tmp/mw-stick-XXXXXX";
    assert(mkdtemp(dir) && chdir(dir)==0);
    assert(source==0 && STICK==4);
    stick_view();
    assert(entries==3 && sizes[2]==2 && current==-1);
    stick_key(PSP_CTRL_UP);
    stick_view();
    stick_key(PSP_CTRL_CIRCLE);
    stick_view();
    assert(entries==2 && current==-1);
    stick_key(PSP_CTRL_CIRCLE);
    stick_view();
    assert(file_view && current==1 && music);
    remember_file(0); assert(!saved[2]);
    local_remote(PSP_HPRM_FORWARD);
    assert(current==2);
    local_remote(FORWARD_10);
    assert(elapsed_ms==10000);
    remember_file(0);
    stick_key(PSP_CTRL_SQUARE);
    assert(liked[2]);
    stick_key(PSP_CTRL_CROSS);
    stick_view();
    assert(pack==2 && item==1 && current==2);
    local_pause=1;
    stick_key(PSP_CTRL_CROSS);
    assert(file_view && current==2 && local_pause && elapsed_ms==10000);
    stick_key(PSP_CTRL_TRIANGLE);
    local_pause=0;
    local_end=1;
    local_remote(0);
    assert(current==1);
    local_remote(PSP_HPRM_BACK);
    stick_key(PSP_CTRL_CROSS);
    assert(file_view && current==2 && !local_pause);
    stick_key(PSP_CTRL_TRIANGLE);
    elapsed_ms=12000; remember_file(0);
    assert(!saved[2]);
    played_blocks=44; remember_file(0);
    stick_key(PSP_CTRL_SELECT);
    stick_view();
    assert(pack==-1 && resume_at==1);
    memset(liked,0,sizeof(liked));
    memset(saved,0,sizeof(saved));
    scanned=0; count=3; index_stick();
    assert(liked[2] && saved[2]==path_id(songs[2]));
    assert(collect(1)==1 && rows[0]==2);
    assert(positions[2]==12 && positions[1]==0);
    count=TRACK_LIMIT;
    for (int i=3;i<count;i++) snprintf(songs[i],512,"ms0:/MUSIC/%d.mp3",i);
    assert(collect(0)==TRACK_LIMIT && rows[4095]==4095);
    remove("journey.dat");
    remove("shelf.old"); remove("shelf.dat");
    assert(chdir("/tmp")==0 && rmdir(dir)==0);
}
