/* 2dui.c — OpenGL-реализация примитивов отрисовки для beui.h. */
#include "render/beui.h"
#include "render/font.h"

#include <GL/gl.h>
#include <stddef.h>

int   g_screen_w = 800;
int   g_screen_h = 600;
float g_ui_scale = 1.0f;

static const Font *g_font = NULL;

static void color_to_rgba(int color, float out[4])
{
    out[0] = (float)((color >> 16) & 0xFF) / 255.0f;
    out[1] = (float)((color >>  8) & 0xFF) / 255.0f;
    out[2] = (float)((color >>  0) & 0xFF) / 255.0f;
    out[3] = 1.0f;
}

void beui_frame_begin(const Font *font, int width, int height)
{
    if (width <= 0) width = 1;
    if (height <= 0) height = 1;

    g_font = font;
    g_screen_w = width;
    g_screen_h = height;

    const float sx = (float)width / 800.0f;
    const float sy = (float)height / 600.0f;
    g_ui_scale = (sx < sy) ? sx : sy;
    if (g_ui_scale < 0.75f) g_ui_scale = 0.75f;
    if (g_ui_scale > 2.5f)  g_ui_scale = 2.5f;

    glViewport(0, 0, width, height);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, (double)width, (double)height, 0.0, -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void beui_frame_end(void)
{
    glPopAttrib();

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();

    glMatrixMode(GL_MODELVIEW);
}

void draw_rect(int x, int y, int w, int h, int color)
{
    if (w <= 0 || h <= 0) return;

    float rgba[4];
    color_to_rgba(color, rgba);

    glDisable(GL_TEXTURE_2D);
    glColor4f(rgba[0], rgba[1], rgba[2], rgba[3]);
    glBegin(GL_QUADS);
        glVertex2i(x,     y);
        glVertex2i(x + w, y);
        glVertex2i(x + w, y + h);
        glVertex2i(x,     y + h);
    glEnd();
}

void draw_text(int x, int y, const char *text, int color, int font_size)
{
    if (!g_font || !text || text[0] == '\0') return;
    if (font_size <= 0) font_size = 14;

    float rgba[4];
    color_to_rgba(color, rgba);

    const float scale = (float)font_size / FONT_PIXEL_SIZE;
    font_draw(g_font, (float)x, (float)y, scale, rgba, text);
}

float beui_text_width(const char *text, int font_size)
{
    if (!g_font || !text || text[0] == '\0') return 0.0f;
    if (font_size <= 0) font_size = 14;
    return font_text_width(g_font, text, (float)font_size / FONT_PIXEL_SIZE);
}

float beui_text_height(int font_size)
{
    if (!g_font) return (float)font_size;
    if (font_size <= 0) font_size = 14;
    return font_line_height(g_font, (float)font_size / FONT_PIXEL_SIZE);
}
