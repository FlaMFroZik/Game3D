#include "render/font_internal.h"

float font_line_height(const Font *font, float scale) {
    return font->line_height * scale;
}

float font_text_width(const Font *font, const char *utf8, float scale) {
    float x = 0.0f;
    const char *p = utf8;

    while (*p) {
        int codepoint = 0;
        const int len = font_decode_utf8(p, &codepoint);
        if (len <= 0) { p += 1; continue; }
        p += len;

        const int idx = font_glyph_index(codepoint);
        x += (idx >= 0) ? font->glyphs[idx].xadvance
                        : font->glyphs[font_glyph_index('n')].xadvance;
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

    float pen_x = 0.0f;
    float baseline = font->ascent;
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
            box.x0 = pen_x;
            box.x1 = pen_x + adv * 0.7f;
            box.y0 = font->ascent * 0.28f;
            box.y1 = font->ascent;
            emit_quad(&box, x, y, scale);
            pen_x += adv;
        }
    }

    glEnd();
    glDisable(GL_TEXTURE_2D);
}
