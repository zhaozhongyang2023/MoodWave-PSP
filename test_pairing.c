#include "pairing.h"
#include <stdlib.h>
#include <unistd.h>
#include <assert.h>
int main(void) {
    char dir[]="/tmp/mw-pair-XXXXXX",host[16],key[33];
    assert(mkdtemp(dir) && !chdir(dir));
    assert(pair_address("192168001002",host) && !strcmp(host,"192.168.1.2"));
    assert(!pair_address("192168999222",host));
    assert(!accept_pair("HTTP/1.0 403 Forbidden\r\n\r\n",host,key));
    assert(accept_pair("HTTP/1.0 200 OK\r\n\r\n0123456789abcdef" "0123456789abcdef",host,key));
    assert(strlen(key)==32 && !remove("hub.cfg"));
    assert(!chdir("/tmp") && !rmdir(dir));
}
