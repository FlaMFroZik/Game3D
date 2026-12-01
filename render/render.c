#include <math.h>
#include <stdio.h>
#include <GL/gl.h>

#include "map/gen.h"
#include "map/map.h"
#include "physics/coll.h"
#include "physics/physics.h"
#include "render/prim.h"
#include "render/render.h"

#define RENDER_PI 3.14159265358979323846

static void render_perspective(GLdouble fov, GLdouble aspect,
                               GLdouble near_plane, GLdouble far_plane) {
    const GLdouble half_angle = fov * RENDER_PI / 360.0;
    const GLdouble top = near_plane * tan(half_angle);
    const GLdouble right = top * aspect;
    glFrustum(-right, right, -top, top, near_plane, far_plane);
}

static void render_look_at(float ex, float ey, float ez, float fx, float fy, float fz) {
    float sx = -fz, sy = 0.0f, sz = fx;
    const float slen = sqrtf(sx * sx + sy * sy + sz * sz);
    if (slen < 1e-6f) return;
    sx /= slen; sz /= slen;

    const float ux = sy * fz - sz * fy;
    const float uy = sz * fx - sx * fz;
    const float uz = sx * fy - sy * fx;

    const GLdouble m[16] = {
        sx, ux, -fx, 0.0,
        sy, uy, -fy, 0.0,
        sz, uz, -fz, 0.0,
        -(sx * ex + sy * ey + sz * ez),
        -(ux * ex + uy * ey + uz * ez),
          fx * ex + fy * ey + fz * ez, 1.0
    };
    glMultMatrixd(m);
}

static float clampf(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

float render_view_radius(const Player *player) {
    const double pitch = (double)clampf(player->pitch, -PHYS_PITCH_LIMIT, PHYS_PITCH_LIMIT);
    const double eye_y = (double)player->y - 0.5 * (double)COLL_HEIGHT * cos(pitch);
    const double fog_end = (double)RENDER_FOG_END;
    return (float)(sqrt(eye_y * eye_y + fog_end * fog_end) + RENDER_VIEW_MARGIN);
}

int render_init(Renderer *r, const char *texture_file) {
    r->sky[0] = 0.45f; r->sky[1] = 0.65f; r->sky[2] = 0.85f; r->sky[3] = 1.0f;
    r->fov = RENDER_FOV; r->near_plane = RENDER_NEAR; r->far_plane = RENDER_FAR;
    r->texture = (Texture){0, 0, 0};

    if (texture_file && texture_file[0] != '\0') r->texture = prim_load_texture(texture_file);
    if (r->texture.id == 0) {
        if (texture_file && texture_file[0] != '\0')
            fprintf(stderr, "Using built-in texture instead of '%s'.\n", texture_file);
        r->texture = prim_make_default_texture();
    }
    return r->texture.id != 0;
}

void render_setup_gl(void) {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogf(GL_FOG_START, RENDER_FOG_START);
    glFogf(GL_FOG_END,   RENDER_FOG_END);
    glHint(GL_FOG_HINT, GL_NICEST);
}

void render_shutdown(Renderer *r) { prim_free_texture(&r->texture); }

void render_clear(const Renderer *r) {
    glClearColor(r->sky[0], r->sky[1], r->sky[2], r->sky[3]);
    glFogfv(GL_FOG_COLOR, r->sky);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void render_camera(const Renderer *r, const Player *player, int width, int height) {
    if (width <= 0 || height <= 0) { width = 1; height = 1; }
    glViewport(0, 0, width, height);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    render_perspective(r->fov, (GLdouble)width / (GLdouble)height, r->near_plane, r->far_plane);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    float dx, dy, dz;
    phys_view_dir(player, &dx, &dy, &dz);
    render_look_at(player->x, player->y, player->z, dx, dy, dz);
}

static int cell_visible(const CellQuad *q, const Player *player, float reach_sq) {
    const float dx = player->x - clampf(player->x, q->x0, q->x1);
    const float dz = player->z - clampf(player->z, q->z0, q->z1);
    return dx * dx + dz * dz <= reach_sq;
}

static void draw_terrain(const Renderer *r, const Player *player) {
    const float reach = render_view_radius(player);
    const float reach_sq = reach * reach;
    glBindTexture(GL_TEXTURE_2D, r->texture.id);

    for (int i = 0; i < gen_chunk_count(); i++) {
        const Chunk *c = gen_chunk_at(i);
        for (int x = 0; x < GEN_CHUNK_SIZE; x++) {
            for (int z = 0; z < GEN_CHUNK_SIZE; z++) {
                CellQuad quad;
                quad.x0 = (float)(c->cx * GEN_CHUNK_SIZE + x) * GEN_CELL_SIZE;
                quad.z0 = (float)(c->cz * GEN_CHUNK_SIZE + z) * GEN_CELL_SIZE;
                quad.x1 = quad.x0 + GEN_CELL_SIZE;
                quad.z1 = quad.z0 + GEN_CELL_SIZE;
                if (!cell_visible(&quad, player, reach_sq)) continue;

                quad.y00 = gen_chunk_y(c, x,     z);
                quad.y10 = gen_chunk_y(c, x + 1, z);
                quad.y01 = gen_chunk_y(c, x,     z + 1);
                quad.y11 = gen_chunk_y(c, x + 1, z + 1);
                prim_draw_cell(&r->texture, &quad);
            }
        }
    }
}

void render_world(const Renderer *r, const Player *player) {
    glEnable(GL_TEXTURE_2D);
    if (map_is_custom()) map_render(&r->texture);
    else draw_terrain(r, player);
    glDisable(GL_TEXTURE_2D);
}

static void draw_remote_player(const MultiplayerRemotePlayer *player) {
    const float hw = 0.28f, bottom = player->y - 1.0f, top = player->y + 0.75f;
    const float left = player->x - hw, right = player->x + hw;
    const float zn = player->z - hw, zf = player->z + hw;

    glColor3f(0.96f, 0.76f, 0.18f);
    glBegin(GL_QUADS);
    glVertex3f(left, top, zn);    glVertex3f(right, top, zn);    glVertex3f(right, top, zf);    glVertex3f(left, top, zf);
    glVertex3f(left, bottom, zf); glVertex3f(right, bottom, zf); glVertex3f(right, bottom, zn); glVertex3f(left, bottom, zn);
    glVertex3f(left, bottom, zn); glVertex3f(right, bottom, zn); glVertex3f(right, top, zn);    glVertex3f(left, top, zn);
    glVertex3f(right, bottom, zf); glVertex3f(left, bottom, zf); glVertex3f(left, top, zf);    glVertex3f(right, top, zf);
    glVertex3f(left, bottom, zf); glVertex3f(left, bottom, zn);  glVertex3f(left, top, zn);    glVertex3f(left, top, zf);
    glVertex3f(right, bottom, zn); glVertex3f(right, bottom, zf); glVertex3f(right, top, zf);  glVertex3f(right, top, zn);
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
    for (int i = 0; i < count; i++) draw_remote_player(&players[i]);
    glColor3f(1.0f, 1.0f, 1.0f);
}
