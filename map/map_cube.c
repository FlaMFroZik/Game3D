#include <math.h>
#include <GL/gl.h>

#include "map/map_internal.h"
#include "render/prim.h"

#define MAP_SUBDIV_STEP 1.0f
#define MAP_MAX_SUBDIV  64

static int calc_subdiv(float len) {
    if (len <= 0.0f) return 1;
    int n = (int)ceilf(len / MAP_SUBDIV_STEP);
    return (n < 1) ? 1 : ((n > MAP_MAX_SUBDIV) ? MAP_MAX_SUBDIV : n);
}

typedef struct {
    const MapObject *cube;
    const Texture *tex;
    int stretch;
} CubeFaceCtx;

static float face_u(const CubeFaceCtx *c, int i, int n, float v) {
    return c->stretch ? ((float)i / (float)n) : prim_tex_u_tile(c->tex, v, c->cube->tile);
}

static float face_v(const CubeFaceCtx *c, int j, int n, float v) {
    return c->stretch ? ((float)j / (float)n) : prim_tex_v_tile(c->tex, v, c->cube->tile);
}

static void emit_face_xy(const CubeFaceCtx *c, float x0, float x1, int nx,
                         float y0, float y1, int ny, float z, int flip) {
    const float dx = (x1 - x0) / (float)nx, dy = (y1 - y0) / (float)ny;
    for (int i = 0; i < nx; i++) {
        const float xa = x0 + (float)i * dx, xb = (i == nx - 1) ? x1 : xa + dx;
        const float ua = face_u(c, i, nx, xa), ub = face_u(c, i + 1, nx, xb);
        for (int j = 0; j < ny; j++) {
            const float ya = y0 + (float)j * dy, yb = (j == ny - 1) ? y1 : ya + dy;
            const float va = face_v(c, j, ny, ya), vb = face_v(c, j + 1, ny, yb);
            const PrimVertex q0[4] = {{ua,va,xa,ya,z},{ub,va,xb,ya,z},{ub,vb,xb,yb,z},{ua,vb,xa,yb,z}};
            const PrimVertex q1[4] = {{ua,va,xa,ya,z},{ua,vb,xa,yb,z},{ub,vb,xb,yb,z},{ub,va,xb,ya,z}};
            prim_emit_quad(flip ? q1 : q0);
        }
    }
}

static void emit_face_xz(const CubeFaceCtx *c, float x0, float x1, int nx,
                         float z0, float z1, int nz, float y, int flip) {
    const float dx = (x1 - x0) / (float)nx, dz = (z1 - z0) / (float)nz;
    for (int i = 0; i < nx; i++) {
        const float xa = x0 + (float)i * dx, xb = (i == nx - 1) ? x1 : xa + dx;
        const float ua = face_u(c, i, nx, xa), ub = face_u(c, i + 1, nx, xb);
        for (int k = 0; k < nz; k++) {
            const float za = z0 + (float)k * dz, zb = (k == nz - 1) ? z1 : za + dz;
            const float va = face_v(c, k, nz, za), vb = face_v(c, k + 1, nz, zb);
            const PrimVertex q0[4] = {{ua,va,xa,y,za},{ua,vb,xa,y,zb},{ub,vb,xb,y,zb},{ub,va,xb,y,za}};
            const PrimVertex q1[4] = {{ua,va,xa,y,za},{ub,va,xb,y,za},{ub,vb,xb,y,zb},{ua,vb,xa,y,zb}};
            prim_emit_quad(flip ? q1 : q0);
        }
    }
}

static void emit_face_zy(const CubeFaceCtx *c, float z0, float z1, int nz,
                         float y0, float y1, int ny, float x, int flip) {
    const float dz = (z1 - z0) / (float)nz, dy = (y1 - y0) / (float)ny;
    for (int k = 0; k < nz; k++) {
        const float za = z0 + (float)k * dz, zb = (k == nz - 1) ? z1 : za + dz;
        const float ua = face_u(c, k, nz, za), ub = face_u(c, k + 1, nz, zb);
        for (int j = 0; j < ny; j++) {
            const float ya = y0 + (float)j * dy, yb = (j == ny - 1) ? y1 : ya + dy;
            const float va = face_v(c, j, ny, ya), vb = face_v(c, j + 1, ny, yb);
            const PrimVertex q0[4] = {{ua,va,x,ya,za},{ua,vb,x,yb,za},{ub,vb,x,yb,zb},{ub,va,x,ya,zb}};
            const PrimVertex q1[4] = {{ua,va,x,ya,za},{ub,va,x,ya,zb},{ub,vb,x,yb,zb},{ua,vb,x,yb,za}};
            prim_emit_quad(flip ? q1 : q0);
        }
    }
}

void map_draw_cube(const MapObject *c, const Texture *tex) {
    const MapBounds b = map_object_bounds(c);
    if (b.max_x <= b.min_x || b.max_y <= b.min_y || b.max_z <= b.min_z) return;
    const int nx = calc_subdiv(b.max_x - b.min_x), ny = calc_subdiv(b.max_y - b.min_y), nz = calc_subdiv(b.max_z - b.min_z);
    const CubeFaceCtx ctx = {c, tex, c->uv == MAP_UV_STRETCH};
    glBegin(GL_TRIANGLES);
    emit_face_xy(&ctx, b.min_x, b.max_x, nx, b.min_y, b.max_y, ny, b.max_z, 0);
    emit_face_xy(&ctx, b.min_x, b.max_x, nx, b.min_y, b.max_y, ny, b.min_z, 1);
    emit_face_xz(&ctx, b.min_x, b.max_x, nx, b.min_z, b.max_z, nz, b.max_y, 0);
    emit_face_xz(&ctx, b.min_x, b.max_x, nx, b.min_z, b.max_z, nz, b.min_y, 1);
    emit_face_zy(&ctx, b.min_z, b.max_z, nz, b.min_y, b.max_y, ny, b.max_x, 0);
    emit_face_zy(&ctx, b.min_z, b.max_z, nz, b.min_y, b.max_y, ny, b.min_x, 1);
    glEnd();
}
