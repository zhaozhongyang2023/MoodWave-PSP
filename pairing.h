#ifndef MW_PAIRING_H
#define MW_PAIRING_H
#include <stdio.h>
#include <string.h>

static int pair_address(const char *digits,char *address) {
    int a,b,c,d;
    if (sscanf(digits,"%3d%3d%3d%3d",&a,&b,&c,&d)!=4 ||
        a<1 || a>223 || a==127 || b<0 || b>255 || c<0 || c>255 || d<0 || d>255) return 0;
    snprintf(address,16,"%d.%d.%d.%d",a,b,c,d);
    return 1;
}

static int accept_pair(const char *reply,const char *address,char *secret) {
    const char *value=strstr(reply,"\r\n\r\n");
    if (!value || strncmp(reply,"HTTP/1.0 200 ",13) || strlen(value+4)!=32 ||
        strspn(value+4,"0123456789abcdef")!=32) return 0;
    FILE *out=fopen("hub.tmp","wb");
    if (!out) return 0;
    int ok=fprintf(out,"%s\n%s\n",address,value+4)>0;
    if (fclose(out) || !ok) return 0;
    remove("hub.old");
    rename("hub.cfg","hub.old");
    if (rename("hub.tmp","hub.cfg")) { rename("hub.old","hub.cfg"); return 0; }
    strcpy(secret,value+4);
    remove("hub.old");
    return 1;
}
#endif
