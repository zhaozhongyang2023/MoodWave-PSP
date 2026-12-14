#ifndef MW_MOTION_H
#define MW_MOTION_H
#include <math.h>
#include <stdio.h>
#include <string.h>

#define SHOTS 185
#define SIDE 172
// Multiple timeline entries use identical pixels. Keep one spare slot for comparison.
#define POSE_LIMIT 64
typedef unsigned short PortraitFrame[SIDE][SIDE];
static PortraitFrame images[POSE_LIMIT+1];
static unsigned short (*portrait[SHOTS])[SIDE];
static int ready, active;
static unsigned short cues[29][SIDE][SIDE];
static int cue_ready,cue,release_shot=-1;
static unsigned long long since;
static unsigned short feather[SIDE][SIDE];


static unsigned arm[49][74][44];
static int arm_ready;
static float position,velocity,speed,rotation;

static void turntable(unsigned dt) {
    float target=active?1.f:0.f;
    if (dt>100) dt=100;
    while (dt) {
        unsigned step=dt>10?10:dt;
        float t=step*.03f;
        speed+=(target-speed)*(active?.20f:.08f)*t;
        rotation+=speed*step;
        if (rotation>=6000) rotation-=6000;
        velocity+=((target-position)*.014f-velocity*.215f)*t;
        position+=velocity*t;
        if (position<=0 || position>=1 ||
            (fabsf(target-position)<.002f && fabsf(velocity)<.001f)) {
            position=target;
            velocity=0;
        }
        if (speed<.001f && !active) speed=0;
        dt-=step;
    }
}

static void draw_arm(unsigned (*v)[512],int mini) {
    if (!arm_ready) return;
    int frame=roundf(position*48),left=mini?71:70,top=mini?88:77;
    for (int y=0;y<74;y++) for (int x=0;x<44;x++) {
        unsigned p=arm[frame][y][x],a=p>>24;
        if (!a) continue;
        unsigned bg=v[top+y][left+x];
        a++;
        unsigned rb=((p&0xff00ff)*a+(bg&0xff00ff)*(256-a))>>8;
        unsigned g=((p&0xff00)*a+(bg&0xff00)*(256-a))>>8;
        v[top+y][left+x]=(rb&0xff00ff)|(g&0xff00);
    }
}

static void load_motion(void) {
    FILE *extra=fopen("cues.bin","rb");
    if (extra) {
        cue_ready=fread(cues,1,sizeof(cues),extra)==sizeof(cues);
        fclose(extra);
    }
    FILE *atlas=fopen("arm.bin","rb");
    if (atlas) {
        arm_ready=fread(arm,1,sizeof(arm),atlas)==sizeof(arm);
        fclose(atlas);
    }
    for (int y=0;y<SIDE;y++) for (int x=0;x<SIDE;x++) {
        float dx=(x-86.f)/85.f,dy=(y-81.f)/(y<81?80.f:89.f);
        float t=(sqrtf(dx*dx+dy*dy)-.54f)/.46f;
        t=fminf(1.f,fmaxf(0.f,t));
        feather[y][x]=roundf(256*(1-t*t*(3-2*t)));
    }
    FILE *file=fopen("portrait.bin","rb");
    if (!file) return;
    ready=0;
    int count=0, i;
    for (i=0;i<SHOTS;i++) {
        if (fread(images[count],sizeof(PortraitFrame),1,file)!=1) break;
        int slot=0;
        while (slot<count && memcmp(images[slot],images[count],sizeof(PortraitFrame))) slot++;
        if (slot==count) {
            if (count==POSE_LIMIT) break;
            count++;
        }
        portrait[i]=images[slot];
    }
    ready=i==SHOTS;
    fclose(file);
}

// One event owns the portrait. No independent overlay for the hands.
static int event_cue(int intent,unsigned long long idle) {
    return (intent==0 || intent==9) && idle>=120000 ? 8 : intent;
}
static int pose(unsigned long long ms) {
    unsigned t=ms>=since ? (unsigned)(ms-since) : 0;
    if (cue_ready) {
        if (cue==2) return SHOTS+(t<800?(int)t/200:4);
        if (cue==5) return SHOTS+5;
        if (cue==6) return SHOTS+11+(t<1040?(int)t/260:4);
        if (cue==8) return SHOTS+16+(t<1640?(int)t/410:4);
        if (release_shot>=0) {
            unsigned duration=(release_shot+1)*170;
            if (t<duration) return SHOTS+release_shot-(int)(t/170);
            t-=duration;
        }
        if (cue==0) return SHOTS+21+(t%7900>=5700 && t%7900<5860);
        if (cue==9) return SHOTS+28;
        if (cue==10) return SHOTS+23;
        if (cue==11) return SHOTS+24;
        if (cue==12) {
            const int speech[]={0,1,2,1,0,1};
            return SHOTS+25+speech[t/180%6];
        }
        if (cue==3) {
            const int tea[]={0,1,2,3,4,5,5,5,5,4,3,2,1,0};
            return SHOTS+5+(t<4620?tea[t/330]:0);
        }
        if (cue==4 && t<3380) {
            const int sea[]={0,1,2,3,4,4,4,4,4,3,2,1,0};
            return SHOTS+11+sea[t/260];
        }
    }
    // Stay responsive throughout the same music event. Voice, reading and
    // quiet moods never enter the ordinary listening schedule.
    if (cue==1) {
        unsigned beat=t%20000;
        int coffee=(t/20000)%3==0;
        if (beat<8000) return beat/50%80;
        if (coffee && beat>=8400 && beat<16400)
            return 80+(beat-8400)*104/8000;
        if (coffee && beat<16400) return 0;
        t=beat-(coffee ? 13600 : 8000);
    }
    // Long quiet intervals retain only an occasional blink.
    unsigned blink=t%(cue==7?14600:7900);
    return blink>=5700 && blink<5850 ? 184 : 0;
}

static void set_cue(int next,unsigned long long ms) {
    if (next==cue) return;
    release_shot=cue==2 ? pose(ms)-SHOTS : -1;
    cue=next;
    since=ms;
}

static void animate(unsigned int (*v)[512], unsigned int (*base)[512],
                    int mini, unsigned long long ms) {
    if (active || rotation>0) {
        int cx=mini?57:60, cy=mini?130:119;
        float angle=rotation*0.00104719755f;
        int c=roundf(cosf(angle)*1024),s=roundf(sinf(angle)*1024);
        for (int y=-17;y<=17;y++) for (int x=-17;x<=17;x++) {
            if (x*x+y*y>289) continue;
            int u=(x*c+y*s+512)>>10, w=(y*c-x*s+512)>>10;
            v[cy+y][cx+x]=base[cy+w][cx+u];
        }
    }
    draw_arm(v,mini);
    int shot=pose(ms);
    if (!ready) return;
    int size=mini?172:132, left=mini?292:328, top=mini?62:84;
    for (int y=0;y<size;y++) {
        const unsigned short *row=shot>=SHOTS ? cues[shot-SHOTS][y*SIDE/size] : portrait[shot][y*SIDE/size];

        for (int x=0;x<size;x++) {
            int a=feather[y*SIDE/size][x*SIDE/size];
            unsigned p=row[x*SIDE/size];
            unsigned rgb=((p&31)<<19)|((p&2016)<<5)|((p&63488)>>8);
            if (a<256) {
                unsigned bg=base[top+y][left+x];
                unsigned rb=((rgb&0xff00ff)*a+(bg&0xff00ff)*(256-a))>>8;
                unsigned g=((rgb&0xff00)*a+(bg&0xff00)*(256-a))>>8;
                rgb=(rb&0xff00ff)|(g&0xff00);
            }
            v[top+y][left+x]=rgb;
        }
    }
}
#endif
