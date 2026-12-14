#ifndef MW_NOTES_H
#define MW_NOTES_H
#include <stdlib.h>
static inline int notes_visible(int playing,int intent) {
    return playing && (intent==1 || intent==3 || intent==4 || intent==7);
}

#include <math.h>
typedef struct { int mean,wait,previous; } NoteMeter;
static inline int note_accent(NoteMeter *m,const short *pcm) {
    int sum=0;
    for(int i=0;i<2048;i+=8) sum+=abs(pcm[i])+abs(pcm[i+1]);
    int level=sum/512;
    int diff=level-m->previous;
    m->previous=level;
    m->mean+=(level-m->mean)/24;
    if(m->wait) {m->wait--;return 0;}
    if(level<65 || diff<m->mean/8 || level<m->mean*9/10) return 0;
    // Group close accents into one slow lift (~1.35 seconds at 44.1 kHz).
    m->wait=57;
    int strength=45+diff*170/(m->mean+50);
    return strength>255?255:strength;
}
typedef struct {float fade,lift[4],speed[4],phase;unsigned beat;} NoteFlow;
static inline void step_notes(NoteFlow *f,float dt,int playing,int energy){
    f->fade=fminf(1,fmaxf(0,f->fade+dt*(playing?0.85f:-0.85f)));
    f->phase+=dt*1.45f;
    if (f->phase>=62.831853f) f->phase-=62.831853f;
    if(energy)f->beat++;
    for(int j=0;j<4;j++){
        float k=2.15f+j*.18f;
        if(playing && energy){
            float kick=(7+energy*.092f)*f->fade*(((j+f->beat)%4)==0?1.3f:.72f);
            f->speed[j]=fmaxf(f->speed[j],kick);
        }
        float q=f->speed[j]+k*f->lift[j],decay=expf(-k*dt);
        f->lift[j]=fminf(7,(f->lift[j]+q*dt)*decay);
        f->speed[j]=(f->speed[j]-k*q*dt)*decay;
    }
}
static inline void paint_notes(unsigned v[][512],int mini,const NoteFlow *f) {
    const int x[]={mini?319:348,mini?423:430,mini?314:342,mini?375:389};
    const int y[]={mini?119:126,mini?126:132,mini?165:164,mini?79:94};
    const unsigned colors[]={0xbee961,0xa492ff,0xffd485,0x88dfff};
    for (int j=0;j<4;j++) {
        float wave=sinf(f->phase+j*1.6f);
        float lift=f->fade*(1+wave+f->lift[j]);
        int rise=(int)lift, fraction=(int)((lift-rise)*256);
        float opacity=f->fade*f->fade*(3-2*f->fade)*fminf(.59f,.385f+.055f*wave+.057f*f->lift[j]);
        for (int a=-6;a<15;a++) {
          int prev=0;
          for (int b=5;b>=-15;b--) {
            int rr=(a-3)*(a-3)+(b+4)*(b+4);
            int alpha=rr<100 ? (100-rr)/6 : 0;
            for (int n=0;n<=(j==0);n++) {
                int u=a-7*n,w=b+2*n;
                if (j>=2) { u=(a*128+(a<0?-50:50))/100; w=(b*128+(b<0?-50:50))/100; }
                int head=u*u*4+w*w*7<=21;
                int stem=u>=1 && u<=2 && w<=0 && w>=-9;
                int beam=!j && a>=1 && a<=9 && b+a/4>=-9 && b+a/4<=-8;
                int flag=j && u>=3 && u<=5 && w-u>=-11 && w-u<=-10;
                if (head || stem || beam || flag) alpha=248;
            }
            int raw=alpha;
            alpha=(int)((alpha*(256-fraction)+prev*fraction)*opacity/256);
            prev=raw;
            if (!alpha) continue;
            unsigned *pixel=&v[y[j]+b-rise][x[j]+a],out=0;
            for (int k=0;k<24;k+=8) {
                unsigned bg=(*pixel>>k)&255,fg=(colors[j]>>k)&255;
                out|=((bg*(256-alpha)+fg*alpha)>>8)<<k;
            }
            *pixel=out;
          }
        }
    }
}
#endif
