#include <GL/gl.h>

#include "render/render.h"

static void draw_remote_player(const MultiplayerRemotePlayer *player) {
    const float half_width = 0.28f;
    const float bottom = player->y - 1.0f;
    const float top = player->y + 0.75f;
    const float left = player->x - half_width;
    const float right = player->x + half_width;
    const float z_near = player->z - half_width;
    const float z_far = player->z + half_width;

    glColor3f(0.96f, 0.76f, 0.18f);
    glBegin(GL_QUADS);
    glVertex3f(left, top, z_near);     glVertex3f(right, top, z_near);
    glVertex3f(right, top, z_far);     glVertex3f(left, top, z_far);
    glVertex3f(left, bottom, z_far);   glVertex3f(right, bottom, z_far);
    glVertex3f(right, bottom, z_near); glVertex3f(left, bottom, z_near);

    glVertex3f(left, bottom, z_near);  glVertex3f(right, bottom, z_near);
    glVertex3f(right, top, z_near);    glVertex3f(left, top, z_near);
    glVertex3f(right, bottom, z_far);  glVertex3f(left, bottom, z_far);
    glVertex3f(left, top, z_far);      glVertex3f(right, top, z_far);
    glVertex3f(left, bottom, z_far);   glVertex3f(left, bottom, z_near);
    glVertex3f(left, top, z_near);     glVertex3f(left, top, z_far);
    glVertex3f(right, bottom, z_near); glVertex3f(right, bottom, z_far);
    glVertex3f(right, top, z_far);     glVertex3f(right, top, z_near);
    glEnd();

    glColor3f(1.0f, 0.94f, 0.54f);
    glBegin(GL_LINES);
    glVertex3f(player->x, player->y, player->z);
    glVertex3f(player->x + player->look_x * 0.9f,
               player->y + player->look_y * 0.9f,
               player->z + player->look_z * 0.9f);
    glEnd();
}

void render_remote_players(const MultiplayerRemotePlayer *players, int count) {
    if (!players || count <= 0) return;

    glDisable(GL_TEXTURE_2D);
    for (int i = 0; i < count; i++) {
        draw_remote_player(&players[i]);
    }
    glColor3f(1.0f, 1.0f, 1.0f);
}
