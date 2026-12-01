#include <GL/gl.h>

#include "render/ui.h"

#define UI_BASE_HEIGHT 600.0f
#define UI_SCALE_MAX   4.0f

const float UI_COLOR_PANEL[4]       = { 0.05f, 0.06f, 0.08f, 0.88f };
const float UI_COLOR_PANEL_EDGE[4]  = { 0.80f, 0.85f, 0.92f, 0.25f };
const float UI_COLOR_BUTTON[4]      = { 0.15f, 0.18f, 0.23f, 0.95f };
const float UI_COLOR_BUTTON_HOT[4]  = { 0.26f, 0.31f, 0.39f, 1.00f };
const float UI_COLOR_BUTTON_EDGE[4] = { 0.70f, 0.76f, 0.84f, 0.35f };
const float UI_COLOR_DANGER[4]      = { 0.42f, 0.13f, 0.12f, 0.95f };
const float UI_COLOR_DANGER_HOT[4]  = { 0.62f, 0.20f, 0.18f, 1.00f };
const float UI_COLOR_TEXT[4]        = { 0.92f, 0.94f, 0.97f, 1.00f };
const float UI_COLOR_TEXT_DIM[4]    = { 0.60f, 0.65f, 0.72f, 1.00f };

void ui_frame_begin(Ui *ui, const Font *font, int width, int height) {
    ui->font = font;
    ui->width = (width > 0) ? width : 1;
    ui->height = (height > 0) ? height : 1;

    ui->scale = (float)ui->height / UI_BASE_HEIGHT;
    if (ui->scale < 1.0f) ui->scale = 1.0f;
    if (ui->scale > UI_SCALE_MAX) ui->scale = UI_SCALE_MAX;

    glViewport(0, 0, ui->width, ui->height);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, (GLdouble)ui->width, (GLdouble)ui->height, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
}

void ui_frame_end(void) {
    glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_FOG);

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

UiRect ui_rect(float x, float y, float w, float h) {
    return (UiRect){x, y, w, h};
}

UiRect ui_centered(const Ui *ui, float w, float h) {
    return ui_rect(((float)ui->width - w) * 0.5f, ((float)ui->height - h) * 0.5f, w, h);
}

UiRect ui_inset(UiRect parent, float inset) {
    UiRect r = {parent.x + inset, parent.y + inset, parent.w - 2.0f * inset, parent.h - 2.0f * inset};
    if (r.w < 0.0f) r.w = 0.0f;
    if (r.h < 0.0f) r.h = 0.0f;
    return r;
}

int ui_contains(const Ui *ui, UiRect r) {
    const float px = (float)ui->pointer_x, py = (float)ui->pointer_y;
    return px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h;
}
