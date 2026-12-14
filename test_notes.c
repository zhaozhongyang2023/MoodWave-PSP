#include <assert.h>
#include <string.h>
#include "notes.h"
static unsigned screen[272][512];
int main(void) {
    NoteMeter meter={0};
    short pcm[2048]={0};
    assert(!note_accent(&meter,pcm));
    for (int i=1;i<2048;i+=2) pcm[i]=-1200;
    assert(note_accent(&meter,pcm)==255);
    for (int i=0;i<57;i++) assert(!note_accent(&meter,pcm));
    assert(!note_accent(&meter,pcm));
    for (int i=1;i<2048;i+=2) pcm[i]=-1800;
    int hit=note_accent(&meter,pcm);
    assert(hit>0 && hit<255);
    assert(!notes_visible(0,1) && !notes_visible(1,2) && !notes_visible(1,5) && !notes_visible(1,6));
    assert(notes_visible(1,1) && notes_visible(1,7));
    for (int m=0;m<2;m++) {
        NoteFlow f={0};
        for(int i=0;i<10;i++) step_notes(&f,.05f,1,0);
        float half=f.fade;
        assert(half>.4f && half<.5f);
        for(int i=0;i<500;i++) {
            step_notes(&f,.05f,1,i%40==0?hit:0);
            memset(screen,0,sizeof screen);
            paint_notes(screen,m,&f);
            int xs[]={m?319:348,m?423:430,m?314:342,m?375:389};
            int ys[]={m?119:126,m?126:132,m?165:164,m?79:94};
            for(int j=0;j<4;j++){
                unsigned brightest=0;
                for(int y=ys[j]-10;y<=ys[j];y++) {
                    unsigned rgb=screen[y][xs[j]];
                    for(int k=0;k<24;k+=8) if(((rgb>>k)&255)>brightest) brightest=(rgb>>k)&255;
                }
                assert(brightest>10 && brightest<150);
            }
        }
        assert(f.fade==1);
        for(int i=0;i<10;i++) step_notes(&f,.05f,0,0);
        assert(fabsf(f.fade+half-1)<.0001f);
        for(int i=0;i<14;i++) step_notes(&f,.05f,0,0);
        assert(f.fade==0);
    }
}
