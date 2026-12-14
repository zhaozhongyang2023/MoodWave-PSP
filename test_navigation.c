#include <assert.h>
#include <string.h>
#include "navigation.h"

int main(void) {
    static unsigned pixels[272][512];
    Focus cursor={0,TRANSPORT,1,1};
    paint_cursor(pixels,cursor);
    Rect box=focus_rect(cursor);
    for (int row=VIEW;row<=TABS;row++) {
        Focus selected={0,row,1,1};
        Rect r=focus_rect(selected);
        memset(pixels,0,sizeof(pixels));
        paint_cursor(pixels,selected);
        int mid=r.x+r.width/2;
        assert(pixels[r.y+12][mid]==0x3c4409);
        assert(!pixels[r.y+12][r.x] && pixels[r.y+25][mid]==0x020200);
        assert(!pixels[r.y-1][mid] && !pixels[r.y+26][mid]);
        for (int y=0;y<26;y++) for (int x=0;x<r.width;x++) {
            unsigned pixel=pixels[r.y+y][r.x+x];
            assert(pixel==pixels[r.y+25-y][r.x+r.width-1-x]);
            assert(pixel!=0xffb6e855);
            if (y>=13) assert(pixel<=pixels[r.y+y-1][r.x+x]);
        }
    }
    unsigned last=0;
    for (unsigned level=0;level<256;level++) {
        unsigned *edge=&pixels[box.y+12][box.x+30];
        *edge=level*0x010101;
        paint_cursor(pixels,cursor);
        unsigned green=(*edge>>8)&255;
        if (level) assert(green>=last && green-last<=1);
        if (level>=208) assert(*edge==(level>233?255:level+22)*0x010101);
        last=green;
    }
    Focus f = {0, TRANSPORT, 1, 1};
    assert(!strcmp(confirm_focus(&f), "toggle"));
    move_focus(&f, -1, 0);
    assert(!strcmp(confirm_focus(&f), "prev"));
    move_focus(&f, -1, 0);
    assert(!strcmp(confirm_focus(&f), "next"));
    move_focus(&f, 0, 1);
    for (int i=0; i<6; i++) {
        assert(confirm_focus(&f)[4] == '0' + (1+i)%6);
        Rect r = focus_rect(f);
        assert(r.x >= 3 && r.x+r.width+3 < 480 && r.y+28 < 272);
        move_focus(&f, 1, 0);
    }
    move_focus(&f, 0, 1);
    assert(f.row == VIEW && confirm_focus(&f)==NULL && f.mini);
    assert(focus_rect(f).y == 224);
    move_focus(&f, 0, -1);
    assert(f.row == VIEW && confirm_focus(&f)==NULL && !f.mini);
    assert(focus_rect(f).y == 193);
    move_focus(&f,0,-1);
    assert(f.row==TABS);
    for (int i=0;i<5;i++) {
        assert(focus_rect(f).x==6+94*i);
        move_focus(&f,1,0);
    }
    move_focus(&f,0,1);
    assert(f.row==TRANSPORT);
}
