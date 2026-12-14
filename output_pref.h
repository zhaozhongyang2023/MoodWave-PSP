#ifndef MW_OUTPUT_PREF_H
#define MW_OUTPUT_PREF_H

#include <stdio.h>

static int output_load(void) {
    FILE *file = fopen("output.cfg", "rb");
    if (!file) return 1;
    int value = fgetc(file);
    int end = fgetc(file);
    fclose(file);
    return value != '0' || end != EOF;
}

static int output_save(int enabled) {
    FILE *file = fopen("output.cfg", "wb");
    if (!file) return -1;
    int result = fputc(enabled ? '1' : '0', file);
    int closed = fclose(file);
    return result == EOF || closed ? -1 : 0;
}
#endif
