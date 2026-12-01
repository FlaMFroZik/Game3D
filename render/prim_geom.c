#include <GL/gl.h>

#include "render/prim.h"

static float texels_per_meter(const Texture *tex, float tile_meters) {
    const int big = (tex->width > tex->height) ? tex->width : tex->height;
    if (big <= 0) return 1.0f;
    if (!(tile_meters > 0.0f)) tile_meters = PRIM_TEX_TILE_METERS;
    return (float)big / tile_meters;
}

float prim_tex_u(const Texture *tex, float meters) {
    return prim_tex_u_tile(tex, meters, 0.0f);
}

float prim_tex_v(const Texture *tex, float meters) {
    return prim_tex_v_tile(tex, meters, 0.0f);
}

float prim_tex_u_tile(const Texture *tex, float meters, float tile_meters) {
    if (tex->width <= 0) return 0.0f;
    return meters * texels_per_meter(tex, tile_meters) / (float)tex->width;
}

float prim_tex_v_tile(const Texture *tex, float meters, float tile_meters) {
    if (tex->height <= 0) return 0.0f;
    return meters * texels_per_meter(tex, tile_meters) / (float)tex->height;
}

void prim_emit_quad(const PrimVertex v[4]) {
    static const int order[6] = {0, 1, 2, 0, 2, 3};

    for (int i = 0; i < 6; i++) {
        const PrimVertex *p = &v[order[i]];
        glTexCoord2f(p->u, p->v);
        glVertex3f(p->x, p->y, p->z);
    }
}

void prim_draw_cell(const Texture *tex, const CellQuad *q) {
    const float u0 = prim_tex_u(tex, q->x0);
    const float u1 = prim_tex_u(tex, q->x1);
    const float v0 = prim_tex_v(tex, q->z0);
    const float v1 = prim_tex_v(tex, q->z1);

    const PrimVertex quad[4] = {
        {u0, v0, q->x0, q->y00, q->z0},
        {u1, v0, q->x1, q->y10, q->z0},
        {u1, v1, q->x1, q->y11, q->z1},
        {u0, v1, q->x0, q->y01, q->z1},
    };

    glBegin(GL_TRIANGLES);
    prim_emit_quad(quad);
    glEnd();
}
