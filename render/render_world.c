#include <GL/gl.h>

#include "map/gen.h"
#include "map/map.h"
#include "render/prim.h"
#include "render/render.h"

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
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
    if (map_is_custom()) {
        map_render(&r->texture);
    } else {
        draw_terrain(r, player);
    }
    glDisable(GL_TEXTURE_2D);
}
