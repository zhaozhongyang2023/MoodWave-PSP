#include <assert.h>
#include <stddef.h>
static int connected,attempts,stops;
static int sceNetApctlGetState(int *wifi) { *wifi=connected; return 0; }
static void sceNetApctlConnect(int profile) { assert(profile==3); attempts++; }
static void sound_update(const char *state) { assert(!*state); stops++; }
#include "resume.h"
int main(void) {
    for (int i=0;i<1000;i++) {
        connected=i%2?4:0;
        const char *action="next";
        char revision[]="old",frame[]="jpeg";
        wake_terminal(&action,revision,frame,i%4==0,3);
        assert(!action && !revision[0] && !frame[0]);
    }
    assert(attempts==500 && stops==750);
}
