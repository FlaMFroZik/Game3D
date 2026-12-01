#include <stdio.h>
#include <stdlib.h>

#include "render/font_internal.h"

unsigned char *font_read_file(const char *path, long *out_size) {
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;

    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return NULL; }
    const long size = ftell(file);
    if (size <= 0) { fclose(file); return NULL; }
    rewind(file);

    unsigned char *data = malloc((size_t)size);
    if (!data) { fclose(file); return NULL; }
    if (fread(data, 1, (size_t)size, file) != (size_t)size) {
        free(data);
        fclose(file);
        return NULL;
    }
    fclose(file);

    *out_size = size;
    return data;
}

int font_glyph_index(int codepoint) {
    if (codepoint >= FONT_ASCII_FIRST && codepoint <= FONT_ASCII_LAST) {
        return codepoint - FONT_ASCII_FIRST;
    }
    if (codepoint >= FONT_CYR_FIRST && codepoint <= FONT_CYR_LAST) {
        return FONT_ASCII_COUNT + (codepoint - FONT_CYR_FIRST);
    }
    if (codepoint == FONT_YO_UPPER) return FONT_ASCII_COUNT + FONT_CYR_COUNT;
    if (codepoint == FONT_YO_LOWER) return FONT_ASCII_COUNT + FONT_CYR_COUNT + 1;
    return -1;
}

int font_decode_utf8(const char *text, int *codepoint) {
    const unsigned char *s = (const unsigned char *)text;
    if (s[0] < 0x80) { *codepoint = s[0]; return s[0] ? 1 : 0; }

    int extra, value;
    if ((s[0] & 0xE0) == 0xC0)      { value = s[0] & 0x1F; extra = 1; }
    else if ((s[0] & 0xF0) == 0xE0) { value = s[0] & 0x0F; extra = 2; }
    else if ((s[0] & 0xF8) == 0xF0) { value = s[0] & 0x07; extra = 3; }
    else return -1;

    for (int i = 1; i <= extra; i++) {
        if ((s[i] & 0xC0) != 0x80) return -1;
        value = (value << 6) | (s[i] & 0x3F);
    }
    *codepoint = value;
    return extra + 1;
}
