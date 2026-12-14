#ifndef MOODWAVE_NAVIGATION_H
#define MOODWAVE_NAVIGATION_H
#include <math.h>

enum Row { VIEW, TRANSPORT, MOOD, TABS };
typedef struct { int mini, row, track, mood; } Focus;
typedef struct { int x, y, width; } Rect;

static int tab;
static void move_focus(Focus *f, int dx, int dy) {
    if (dy) {
        static const int next[]={TABS,MOOD,VIEW,TRANSPORT};
        static const int prev[]={MOOD,TABS,TRANSPORT,VIEW};
        f->row=f->mini ? 1-f->row : dy>0 ? next[f->row] : prev[f->row];
    } else if (f->row==TABS) {
        tab=(tab+dx+5)%5;
    } else if (f->row == TRANSPORT) {
        f->track = (f->track + dx + 3) % 3;
    } else if (f->row == MOOD) {
        f->mood = (f->mood + dx + 6) % 6;
    }
}

static Rect focus_rect(Focus f) {
    if (f.row == TABS) return (Rect){6+94*tab,39,92};
    if (f.row == VIEW) return (Rect){411, 5, 59};
    if (f.row == MOOD) return (Rect){10 + 77*f.mood, 237, 74};
    return (Rect){(f.mini ? 14 : 58) + 84*f.track, f.mini ? 224 : 193, 77};
}

static const char *confirm_focus(Focus *f) {
    static const char *transport[] = {"prev", "toggle", "next"};
    static const char *moods[] = {"mood0","mood1","mood2","mood3","mood4","mood5"};
    if (f->row == VIEW) {
        f->mini = !f->mini;
        f->row = TRANSPORT;
        return NULL;
    }
    return f->row == MOOD ? moods[f->mood] : transport[f->track];
}
// Apply the soft focus once to the freshly decoded snapshot, not each animation frame.
static inline void paint_cursor(unsigned int (*pixels)[512],Focus f) {
    Rect r=focus_rect(f);
    float half=r.width*.5f-4;
    for (int y=0;y<26;y++) {
        float dy=(y-12.5f)/13.f;
        for (int x=0;x<r.width;x++) {
            float dx=(x-(r.width-1)*.5f)/half;
            float a=powf(fmaxf(0,1-dx*dx-dy*dy),1.4f);
            unsigned *p=&pixels[r.y+y][r.x+x];
            int red=*p&255,g=(*p>>8)&255,b=(*p>>16)&255;
            float ink=fminf(1,fmaxf(0,(g-27)/181.f));
            float light=a*(1-ink);
            red+=roundf(light*9+ink*22);
            g+=roundf(light*68+ink*22);
            b+=roundf(light*60+ink*22);
            *p=(int)fminf(255,red)|((int)fminf(255,g)<<8)|((int)fminf(255,b)<<16);
        }
    }
}
#endif
