#include <GL/gl.h>

#include "render/ui.h"

#define UI_TEXT_FACTOR 0.6f

void ui_fill(UiRect r, const float rgba[4]) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    glDisable(GL_TEXTURE_2D);
    glColor4fv(rgba);
    glBegin(GL_QUADS);
    glVertex2f(r.x,       r.y);
    glVertex2f(r.x + r.w, r.y);
    glVertex2f(r.x + r.w, r.y + r.h);
    glVertex2f(r.x,       r.y + r.h);
    glEnd();
}

void ui_border(UiRect r, float thickness, const float rgba[4]) {
    if (thickness <= 0.0f) return;
    ui_fill(ui_rect(r.x, r.y, r.w, thickness), rgba);
    ui_fill(ui_rect(r.x, r.y + r.h - thickness, r.w, thickness), rgba);
    ui_fill(ui_rect(r.x, r.y, thickness, r.h), rgba);
    ui_fill(ui_rect(r.x + r.w - thickness, r.y, thickness, r.h), rgba);
}

static float ui_font_scale(const Ui *ui, float scale) {
    return scale * UI_TEXT_FACTOR * ui->scale;
}

void ui_label(const Ui *ui, float x, float y, float scale,
              const float rgba[4], const char *text) {
    if (!text) return;
    font_draw(ui->font, x, y, ui_font_scale(ui, scale), rgba, text);
}

void ui_label_in(const Ui *ui, UiRect r, float scale,
                 const float rgba[4], const char *text) {
    if (!text) return;
    const float w = ui_text_width(ui, text, scale);
    const float h = ui_text_height(ui, scale);
    ui_label(ui, r.x + (r.w - w) * 0.5f, r.y + (r.h - h) * 0.5f, scale, rgba, text);
}

float ui_text_width(const Ui *ui, const char *text, float scale) {
    return font_text_width(ui->font, text, ui_font_scale(ui, scale));
}

float ui_text_height(const Ui *ui, float scale) {
    return font_line_height(ui->font, ui_font_scale(ui, scale));
}

int ui_button(Ui *ui, UiRect r, const char *label, UiButtonStyle style) {
    const int hot = ui_contains(ui, r);
    const float thickness = (ui->scale > 1.5f) ? 2.0f : 1.0f;

    if (style == UI_BUTTON_DANGER) {
        ui_fill(r, hot ? UI_COLOR_DANGER_HOT : UI_COLOR_DANGER);
    } else {
        ui_fill(r, hot ? UI_COLOR_BUTTON_HOT : UI_COLOR_BUTTON);
    }
    ui_border(r, thickness, UI_COLOR_BUTTON_EDGE);
    ui_label_in(ui, r, 1.0f, UI_COLOR_TEXT, label);

    return hot && ui->clicked;
}
