#include <math.h>
#include <stdio.h>
#include <GL/gl.h>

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
