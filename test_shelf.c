#include <assert.h>
#include "shelf.h"
int main(void) {
    char name[512];
    assert(source==0 && resume_at==0);
    assert(!folder_name("ms0:/MUSIC/one.mp3",name));
    assert(folder_name("ms0:/MUSIC/古典/春/one.mp3",name));
    assert(!strcmp(name,"古典/春"));
    assert(path_id("古典/春")!=path_id("古典/夏"));
    assert(list_move(0,5,-1)==4 && list_move(4,5,1)==0);
    assert(list_move(3,5,4)==4 && list_move(0,5,-4)==4);
    assert(list_move(0,0,-1)==0);
    for(int size=1;size<=512;size++)
        for(int i=0;i<size;i++)
            for(int step=-4;step<=4;step+=8) {
                int next=list_move(i,size,step);
                assert(next>=0 && next<size);
            }
}
