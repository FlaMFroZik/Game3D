#ifndef FONT_INTERNAL_H
#define FONT_INTERNAL_H

/* Внутреннее состояние шрифта и кодировки UTF-8. */

#include <GL/gl.h>

#include "render/font.h"
#include "stb_truetype.h"

#define FONT_ASCII_FIRST 0x20
#define FONT_ASCII_LAST  0x7E
#define FONT_CYR_FIRST   0x410
#define FONT_CYR_LAST    0x44F
#define FONT_YO_UPPER    0x401
#define FONT_YO_LOWER    0x451

#define FONT_ASCII_COUNT (FONT_ASCII_LAST - FONT_ASCII_FIRST + 1)
#define FONT_CYR_COUNT   (FONT_CYR_LAST - FONT_CYR_FIRST + 1)
#define FONT_GLYPH_COUNT (FONT_ASCII_COUNT + FONT_CYR_COUNT + 2)

#define FONT_ATLAS_WIDTH  1024
#define FONT_ATLAS_HEIGHT 512
#define FONT_SOLID_ROWS   8
#define FONT_OVERSAMPLE   2

struct Font {
    GLuint texture;
    int atlas_width;
    int atlas_height;
    float pixel_size;
    float ascent;
    float descent;
    float line_height;
    stbtt_packedchar glyphs[FONT_GLYPH_COUNT];
};

unsigned char *font_read_file(const char *path, long *out_size);
int font_glyph_index(int codepoint);
int font_decode_utf8(const char *text, int *codepoint);
GLuint font_upload_atlas(const unsigned char *coverage, int width, int height);

#endif /* FONT_INTERNAL_H */
