#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#include "map/gen.h"
#include "map/gen_noise.h"

static Chunk chunk_pool[GEN_MAX_CHUNKS];
static int   chunk_count = 0;
static int   view_radius = GEN_VIEW_RADIUS_MIN;

void gen_set_view_radius(float meters) {
    int chunks = 0;
    if (meters > 0.0f) {
        chunks = (int)ceilf(meters / GEN_CELL_SIZE / (float)GEN_CHUNK_SIZE);
    }
    view_radius = gen_clamp_int(chunks, GEN_VIEW_RADIUS_MIN, GEN_VIEW_RADIUS_MAX);
}

int gen_view_radius(void) {
    return view_radius;
}

void gen_init(void) {
    chunk_count = 0;
    view_radius = GEN_VIEW_RADIUS_MIN;
    uint64_t now = (uint64_t)time(NULL);
    gen_noise_set_seed((uint32_t)(now ^ (now >> 32)));
}

int gen_chunk_count(void) {
    return chunk_count;
}

const Chunk *gen_chunk_at(int index) {
    if (index < 0 || index >= chunk_count) return NULL;
    return &chunk_pool[index];
}

Chunk *gen_find_chunk(int cx, int cz) {
    for (int i = 0; i < chunk_count; i++) {
        if (chunk_pool[i].cx == cx && chunk_pool[i].cz == cz) return &chunk_pool[i];
    }
    return NULL;
}

static Chunk *load_chunk(int cx, int cz) {
    if (chunk_count >= GEN_MAX_CHUNKS) return NULL;

    Chunk *c = &chunk_pool[chunk_count];
    c->cx = cx;
    c->cz = cz;

    const int base_wx = cx * GEN_CHUNK_SIZE;
    const int base_wz = cz * GEN_CHUNK_SIZE;
    for (int x = 0; x < GEN_CHUNK_VERTS; x++) {
        for (int z = 0; z < GEN_CHUNK_VERTS; z++) {
            c->height[x][z] = (GenHeight)gen_noise_cell_height(base_wx + x, base_wz + z);
        }
    }
    chunk_count++;
    return c;
}

static void unload_far_chunks(int pcx, int pcz) {
    const int keep = view_radius + 1;
    for (int i = 0; i < chunk_count; ) {
        Chunk *c = &chunk_pool[i];
        int dx = c->cx - pcx;
        int dz = c->cz - pcz;
        if (dx < 0) dx = -dx;
        if (dz < 0) dz = -dz;

        if (dx > keep || dz > keep) {
            chunk_pool[i] = chunk_pool[chunk_count - 1];
            chunk_count--;
        } else {
            i++;
        }
    }
}

void gen_update_chunks(float cam_x, float cam_z) {
    const int pcx = gen_chunk_coord(gen_world_to_cell(cam_x));
    const int pcz = gen_chunk_coord(gen_world_to_cell(cam_z));

    unload_far_chunks(pcx, pcz);

    int generated = 0;
    for (int dx = -view_radius; dx <= view_radius && generated < GEN_MAX_CHUNKS_PER_FRAME; dx++) {
        for (int dz = -view_radius; dz <= view_radius && generated < GEN_MAX_CHUNKS_PER_FRAME; dz++) {
            const int cx = pcx + dx;
            const int cz = pcz + dz;
            if (gen_find_chunk(cx, cz)) continue;
            if (!load_chunk(cx, cz)) return;
            generated++;
        }
    }
}
