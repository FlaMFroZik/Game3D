#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#include <stdio.h>
#include <stdlib.h>

#include "render/font.h"

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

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

static unsigned char *font_read_file(const char *path, long *out_size) {
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return NULL; }
    const long size = ftell(file);
    if (size <= 0) { fclose(file); return NULL; }
    rewind(file);

    unsigned char *data = malloc((size_t)size);
    if (!data || fread(data, 1, (size_t)size, file) != (size_t)size) {
        free(data);
        fclose(file);
        return NULL;
    }
    fclose(file);
    *out_size = size;
    return data;
}

static int font_glyph_index(int codepoint) {
    if (codepoint >= FONT_ASCII_FIRST && codepoint <= FONT_ASCII_LAST)
        return codepoint - FONT_ASCII_FIRST;
    if (codepoint >= FONT_CYR_FIRST && codepoint <= FONT_CYR_LAST)
        return FONT_ASCII_COUNT + (codepoint - FONT_CYR_FIRST);
    if (codepoint == FONT_YO_UPPER) return FONT_ASCII_COUNT + FONT_CYR_COUNT;
    if (codepoint == FONT_YO_LOWER) return FONT_ASCII_COUNT + FONT_CYR_COUNT + 1;
    return -1;
}

static int font_decode_utf8(const char *text, int *codepoint) {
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

static GLuint upload_atlas(const unsigned char *coverage, int width, int height) {
    const size_t pixels = (size_t)width * (size_t)height;
    unsigned char *rgba = malloc(pixels * 4);
    if (!rgba) return 0;

    for (size_t i = 0; i < pixels; i++) {
        rgba[i * 4 + 0] = 255;
        rgba[i * 4 + 1] = 255;
        rgba[i * 4 + 2] = 255;
        rgba[i * 4 + 3] = coverage[i];
    }

    GLuint texture = 0;
    glGenTextures(1, &texture);
    if (texture != 0) {
        glBindTexture(GL_TEXTURE_2D, texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    free(rgba);
    return texture;
}

static int pack_ranges(Font *font, const unsigned char *data, unsigned char *cov) {
    stbtt_pack_context pack;
    if (!stbtt_PackBegin(&pack, cov, font->atlas_width,
                         font->atlas_height - FONT_SOLID_ROWS, 0, 1, NULL)) return 0;
    pack.skip_missing = 1;
    stbtt_PackSetOversampling(&pack, FONT_OVERSAMPLE, FONT_OVERSAMPLE);

    int ok = stbtt_PackFontRange(&pack, data, 0, font->pixel_size,
                                 FONT_ASCII_FIRST, FONT_ASCII_COUNT, font->glyphs);
    ok &= stbtt_PackFontRange(&pack, data, 0, font->pixel_size,
                              FONT_CYR_FIRST, FONT_CYR_COUNT, font->glyphs + FONT_ASCII_COUNT);
    ok &= stbtt_PackFontRange(&pack, data, 0, font->pixel_size,
                              FONT_YO_UPPER, 1, font->glyphs + FONT_ASCII_COUNT + FONT_CYR_COUNT);
    ok &= stbtt_PackFontRange(&pack, data, 0, font->pixel_size,
                              FONT_YO_LOWER, 1, font->glyphs + FONT_ASCII_COUNT + FONT_CYR_COUNT + 1);
    stbtt_PackEnd(&pack);
    return ok;
}

Font *font_create(const char *ttf_path, float pixel_size) {
    long size = 0;
    unsigned char *data = font_read_file(ttf_path, &size);
    if (!data) { fprintf(stderr, "Cannot read font file: %s\n", ttf_path); return NULL; }

    stbtt_fontinfo info;
    if (!stbtt_InitFont(&info, data, stbtt_GetFontOffsetForIndex(data, 0))) {
        fprintf(stderr, "Not a TrueType font: %s\n", ttf_path);
        free(data);
        return NULL;
    }

    Font *font = calloc(1, sizeof(Font));
    unsigned char *cov = calloc((size_t)FONT_ATLAS_WIDTH * FONT_ATLAS_HEIGHT, 1);
    if (!font || !cov) { free(cov); free(font); free(data); return NULL; }

    font->pixel_size = pixel_size;
    font->atlas_width = FONT_ATLAS_WIDTH;
    font->atlas_height = FONT_ATLAS_HEIGHT;

    int ascent = 0, descent = 0, gap = 0;
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &gap);
    const float sc = stbtt_ScaleForMappingEmToPixels(&info, pixel_size);
    font->ascent = (float)ascent * sc;
    font->descent = (float)descent * sc;
    font->line_height = (float)(ascent - descent + gap) * sc;

    const int packed = pack_ranges(font, data, cov);
    free(data);
    if (!packed) { fprintf(stderr, "Cannot bake font atlas: %s\n", ttf_path); free(cov); free(font); return NULL; }

    for (int y = font->atlas_height - FONT_SOLID_ROWS; y < font->atlas_height; y++)
        for (int x = 0; x < font->atlas_width; x++)
            cov[(size_t)y * (size_t)font->atlas_width + (size_t)x] = 255;

    font->texture = upload_atlas(cov, font->atlas_width, font->atlas_height);
    free(cov);
    if (!font->texture) { free(font); return NULL; }
    return font;
}

void font_destroy(Font *font) {
    if (!font) return;
    if (font->texture) glDeleteTextures(1, &font->texture);
    free(font);
}

float font_line_height(const Font *font, float scale) {
    return font->line_height * scale;
}

float font_text_width(const Font *font, const char *utf8, float scale) {
    float x = 0.0f;
    const char *p = utf8;
    while (*p) {
        int cp = 0;
        const int len = font_decode_utf8(p, &cp);
        if (len <= 0) { p += 1; continue; }
        p += len;
        const int idx = font_glyph_index(cp);
        x += (idx >= 0) ? font->glyphs[idx].xadvance : font->glyphs[font_glyph_index('n')].xadvance;
    }
    return x * scale;
}

static void emit_quad(const stbtt_aligned_quad *q, float x, float y, float scale) {
    const float x0 = x + q->x0 * scale, y0 = y + q->y0 * scale;
    const float x1 = x + q->x1 * scale, y1 = y + q->y1 * scale;
    glTexCoord2f(q->s0, q->t0); glVertex2f(x0, y0);
    glTexCoord2f(q->s1, q->t0); glVertex2f(x1, y0);
    glTexCoord2f(q->s1, q->t1); glVertex2f(x1, y1);
    glTexCoord2f(q->s0, q->t1); glVertex2f(x0, y1);
}

void font_draw(const Font *font, float x, float y, float scale,
               const float rgba[4], const char *utf8) {
    if (!font || !font->texture || !utf8) return;

    glBindTexture(GL_TEXTURE_2D, font->texture);
    glEnable(GL_TEXTURE_2D);
    glColor4fv(rgba);
    glBegin(GL_QUADS);

    float pen_x = 0.0f, baseline = font->ascent;
    const char *p = utf8;
    while (*p) {
        int cp = 0;
        const int len = font_decode_utf8(p, &cp);
        if (len <= 0) { p += 1; continue; }
        p += len;

        const int idx = font_glyph_index(cp);
        if (idx >= 0) {
            stbtt_aligned_quad quad;
            stbtt_GetPackedQuad(font->glyphs, font->atlas_width, font->atlas_height,
                                idx, &pen_x, &baseline, &quad, 0);
            emit_quad(&quad, x, y, scale);
        } else {
            const float adv = font->glyphs[font_glyph_index('n')].xadvance;
            stbtt_aligned_quad box = {0};
            box.s0 = box.s1 = 4.5f / (float)font->atlas_width;
            box.t0 = box.t1 = ((float)font->atlas_height - 3.5f) / (float)font->atlas_height;
            box.x0 = pen_x; box.x1 = pen_x + adv * 0.7f;
            box.y0 = font->ascent * 0.28f; box.y1 = font->ascent;
            emit_quad(&box, x, y, scale);
            pen_x += adv;
        }
    }

    glEnd();
    glDisable(GL_TEXTURE_2D);
}
