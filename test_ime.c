#include <assert.h>
#include "ime.h"
int main(void) {
    assert(key_center(0,10)==38 && key_center(9,10)==442);
    assert(key_row(0,2)[5]=='N' && key_row(2,1)[3]==' ');
    char list[4096],name[41]="",hex[81];
    const char *words[]={"ZHOU","JIE","LUN"};
    for (int i=0;i<3;i++) {
        assert(candidates(words[i],list)>0);
        strncat(name,list,3);
    }
    assert(!strcmp(name,"周杰伦"));
    erase_last(name);
    assert(!strcmp(name,"周杰"));
    query_hex(name,hex);
    assert(!strcmp(hex,"e591a8e69db0"));
    assert(candidates("ZZZZ",list)==0);
}
