#include <assert.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include "output_pref.h"

int main(void) {
    char tmp[] = "/tmp/mw-output-XXXXXX";
    assert(mkdtemp(tmp) && chdir(tmp)==0);
    assert(output_load()==1);
    assert(output_save(0)==0 && output_load()==0);
    assert(output_save(1)==0 && output_load()==1);
    FILE *f=fopen("output.cfg","wb");
    assert(f && fputs("0bad",f)>=0 && fclose(f)==0);
    assert(output_load()==1);
    assert(unlink("output.cfg")==0 && mkdir("output.cfg",0700)==0);
    assert(output_save(0)<0);
    assert(rmdir("output.cfg")==0 && chdir("/")==0 && rmdir(tmp)==0);
}
