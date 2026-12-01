#include <math.h>

#include "map/gen.h"
#include "map/gen_noise.h"

int gen_cell_height(int wx, int wz) {
    const int cx = gen_chunk_coord(wx);
    const int cz = gen_chunk_coord(wz);
    const Chunk *c = gen_find_chunk(cx, cz);
    if (c) {
        return c->height[wx - cx * GEN_CHUNK_SIZE][wz - cz * GEN_CHUNK_SIZE];
    }
    return gen_noise_cell_height(wx, wz);
}

static float height_to_y(int q) {
    return (float)q * GEN_HEIGHT_STEP + GEN_TERRAIN_OFFSET;
}

static float cell_y(int wx, int wz) {
    return height_to_y(gen_cell_height(wx, wz));
}

float gen_sample_height(float x, float z) {
    const float fx = x / GEN_CELL_SIZE;
    const float fz = z / GEN_CELL_SIZE;
    const int wx0 = (int)floorf(fx);
    const int wz0 = (int)floorf(fz);
    const float tx = fx - (float)wx0;
    const float tz = fz - (float)wz0;

    const float hx0 = cell_y(wx0,     wz0)     * (1.0f - tx) + cell_y(wx0 + 1, wz0)     * tx;
    const float hx1 = cell_y(wx0,     wz0 + 1) * (1.0f - tx) + cell_y(wx0 + 1, wz0 + 1) * tx;
    return hx0 * (1.0f - tz) + hx1 * tz;
}

float gen_chunk_y(const Chunk *c, int lx, int lz) {
    lx = gen_clamp_int(lx, 0, GEN_CHUNK_SIZE);
    lz = gen_clamp_int(lz, 0, GEN_CHUNK_SIZE);
    return height_to_y(c->height[lx][lz]);
}

int gen_floor_div(int a, int b) {
    int q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) q--;
    return q;
}

int gen_chunk_coord(int cell) {
    return gen_floor_div(cell, GEN_CHUNK_SIZE);
}

int gen_world_to_cell(float w) {
    return (int)floorf(w / GEN_CELL_SIZE);
}
