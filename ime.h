#ifndef MW_IME_H
#define MW_IME_H
#include <stdio.h>
#include <string.h>

static const char *key_row(int mode,int y) {
    static const char *letters[]={"QWERTYUIOP","ASDFGHJKL","ZXCVBNM"};
    static const char *symbols[]={"1234567890","-&. "};
    return mode==2?symbols[y]:letters[y];
}

static int key_center(int x,int count) {
    return 240+(2*x-count+1)*45/2;
}

static int candidates(const char *syllable, char *out) {
    out[0]=0;
    if (!*syllable) return 0;
    FILE *f=fopen("pinyin.txt","rb");
    if (!f) return 0;
    char line[4096];
    size_t n=strlen(syllable);
    while (fgets(line,sizeof(line),f)) {
        if (!strncmp(line,syllable,n) && line[n]==' ') {
            line[strcspn(line,"\r\n")]=0;
            strcpy(out,line+n+1);
            break;
        }
    }
    fclose(f);
    return strlen(out)/3;
}

static void erase_last(char *text) {
    size_t n=strlen(text);
    if (!n) return;
    do { n--; } while (n && ((unsigned char)text[n]&192)==128);
    text[n]=0;
}

static void query_hex(const char *text, char *out) {
    while (*text) {
        snprintf(out,3,"%02x",(unsigned char)*text++);
        out+=2;
    }
    *out=0;
}
#endif
