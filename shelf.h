#ifndef MW_SHELF_H
#define MW_SHELF_H
#include <string.h>
#include <stdio.h>

enum { LIBRARY=5, STICK=4, LIKES=5, SOURCES=6 };
static int source, resume_at;

static int list_move(int index,int size,int step) {
    if (size<=0) return 0;
    if (step==4 || step==-4) {
        int row=index%4,pages=(size+3)/4;
        int target=((index/4+pages+(step>0?1:-1))%pages)*4+row;
        return target<size?target:size-1;
    }
    return (index+size+step)%size;
}

static int folder_name(const char *song,char *name) {
    const char *base=song+strlen("ms0:/MUSIC/");
    const char *slash=strrchr(base,'/');
    if (!slash) return 0;
    memcpy(name,base,slash-base);
    name[slash-base]=0;
    return 1;
}

static unsigned path_id(const char *s) {
    unsigned id=2166136261u;
    while (*s) id=(id^(unsigned char)*s++)*16777619u;
    return id;
}
#endif
