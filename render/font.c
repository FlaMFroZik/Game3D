#define STB_TRUETYPE_IMPLEMENTATION
#include <stdio.h>
#include <stdlib.h>

#include "render/font_internal.h"

static int pack_ranges(Font *font, const unsigned char *data, unsigned char *cov) {
    stbtt_pack_context pack;
    if (!stbtt_PackBegin(&pack, cov, font->atlas_width,
                         font->atlas_height - FONT_SOLID_ROWS, 0, 1, NULL)) {
        return 0;
    }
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
    if (!packed) { free(cov); free(font); return NULL; }

    for (int y = font->atlas_height - FONT_SOLID_ROWS; y < font->atlas_height; y++)
        for (int x = 0; x < font->atlas_width; x++)
            cov[(size_t)y * (size_t)font->atlas_width + (size_t)x] = 255;

    font->texture = font_upload_atlas(cov, font->atlas_width, font->atlas_height);
    free(cov);
    if (!font->texture) { free(font); return NULL; }
    return font;
}

void font_destroy(Font *font) {
    if (!font) return;
    if (font->texture) glDeleteTextures(1, &font->texture);
    free(font);
}
