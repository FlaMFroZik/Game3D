#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#include "map/gen.h"

#define GEN_MAX_HEIGHT_Q    (GEN_MAX_HEIGHT * GEN_HEIGHT_SUBDIV)
#define GEN_TERRACE_Q       (GEN_TERRACE_STEP * GEN_HEIGHT_SUBDIV)
#define GEN_TERRACE_ROUGH_Q (GEN_TERRACE_ROUGH * GEN_HEIGHT_SUBDIV)

_Static_assert(GEN_MAX_HEIGHT_Q <= 255, "высота не влезает в GenHeight");

static uint32_t gen_seed;
static Chunk chunk_pool[GEN_MAX_CHUNKS];
static int chunk_count = 0;
static int view_radius = GEN_VIEW_RADIUS_MIN;

static int clampi(int v, int lo, int hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static float clamp01(float v) {
    return (v < 0.0f) ? 0.0f : ((v > 1.0f) ? 1.0f : v);
}

static uint32_t hash2(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + gen_seed;
    h ^= h >> 13;
    h *= 1274126177u;
    h ^= h >> 16;
    return h;
}

static float hash01(int x, int y) {
    return (float)(hash2(x, y) >> 8) * (1.0f / 16777216.0f);
}

static float smooth01(float t) {
    return t * t * t * (t * (6.0f * t - 15.0f) + 10.0f);
}

static float value_noise(float x, float y) {
    const int x0 = (int)floorf(x), y0 = (int)floorf(y);
    const float tx = smooth01(x - (float)x0), ty = smooth01(y - (float)y0);
    const float n00 = hash01(x0,     y0),     n10 = hash01(x0 + 1, y0);
    const float n01 = hash01(x0,     y0 + 1), n11 = hash01(x0 + 1, y0 + 1);
    const float nx0 = n00 + (n10 - n00) * tx;
    const float nx1 = n01 + (n11 - n01) * tx;
    return nx0 + (nx1 - nx0) * ty;
}

static float terrain_shape(int wx, int wz) {
    const float fx = (float)wx, fz = (float)wz, s = 1.0f / GEN_NOISE_SCALE;
    float n = value_noise(fx * s, fz * s)
            + 0.45f * value_noise(fx * 2.0f * s, fz * 2.0f * s)
            + 0.20f * value_noise(fx * 4.0f * s, fz * 4.0f * s);
    n *= 1.0f / 1.65f;

    const float hill = smooth01(clamp01((n - GEN_PLAINS_CUTOFF) * GEN_PLAINS_GAIN));
    const float m = value_noise(fx * (0.5f * s) + 41.3f, fz * (0.5f * s) - 17.7f);
    const float relief = GEN_RELIEF_FLOOR + (1.0f - GEN_RELIEF_FLOOR) *
                         smooth01(clamp01((m - 0.35f) * (1.0f / 0.5f)));

    float base = value_noise(fx * (0.8f * s) - 83.1f, fz * (0.8f * s) + 29.7f)
               + 0.5f * value_noise(fx * 1.6f * s + 13.0f, fz * 1.6f * s - 61.0f);
    base = clamp01(base * (1.0f / 1.5f));

    return (float)GEN_PLAIN_ROUGH * base
         + hill * relief * (float)(GEN_MAX_HEIGHT - GEN_PLAIN_ROUGH);
}

static int raw_cell_height(int wx, int wz) {
    int q = (int)(terrain_shape(wx, wz) * (float)GEN_HEIGHT_SUBDIV + 0.5f);
    if (GEN_TERRACE_Q > 1) {
        q -= q % GEN_TERRACE_Q;
        q += (int)(hash01(wx, wz) * (float)(2 * GEN_TERRACE_ROUGH_Q + 1)) - GEN_TERRACE_ROUGH_Q;
    }
    return clampi(q, 0, GEN_MAX_HEIGHT_Q);
}

void gen_set_view_radius(float meters) {
    const int chunks = (meters > 0.0f) ? (int)ceilf(meters / GEN_CELL_SIZE / (float)GEN_CHUNK_SIZE) : 0;
    view_radius = clampi(chunks, GEN_VIEW_RADIUS_MIN, GEN_VIEW_RADIUS_MAX);
}

int gen_view_radius(void) { return view_radius; }

void gen_init(void) {
    chunk_count = 0;
    view_radius = GEN_VIEW_RADIUS_MIN;
    const uint64_t now = (uint64_t)time(NULL);
    gen_seed = (uint32_t)(now ^ (now >> 32));
}

int gen_chunk_count(void) { return chunk_count; }

const Chunk *gen_chunk_at(int index) {
    return (index >= 0 && index < chunk_count) ? &chunk_pool[index] : NULL;
}

Chunk *gen_find_chunk(int cx, int cz) {
    for (int i = 0; i < chunk_count; i++)
        if (chunk_pool[i].cx == cx && chunk_pool[i].cz == cz) return &chunk_pool[i];
    return NULL;
}

static Chunk *load_chunk(int cx, int cz) {
    if (chunk_count >= GEN_MAX_CHUNKS) return NULL;
    Chunk *c = &chunk_pool[chunk_count];
    c->cx = cx; c->cz = cz;
    const int base_wx = cx * GEN_CHUNK_SIZE, base_wz = cz * GEN_CHUNK_SIZE;
    for (int x = 0; x < GEN_CHUNK_VERTS; x++)
        for (int z = 0; z < GEN_CHUNK_VERTS; z++)
            c->height[x][z] = (GenHeight)raw_cell_height(base_wx + x, base_wz + z);
    chunk_count++;
    return c;
}

static void unload_far_chunks(int pcx, int pcz) {
    const int keep = view_radius + 1;
    for (int i = 0; i < chunk_count; ) {
        int dx = chunk_pool[i].cx - pcx, dz = chunk_pool[i].cz - pcz;
        if (dx < 0) dx = -dx;
        if (dz < 0) dz = -dz;
        if (dx > keep || dz > keep) chunk_pool[i] = chunk_pool[--chunk_count];
        else i++;
    }
}

void gen_update_chunks(float cam_x, float cam_z) {
    const int pcx = gen_chunk_coord(gen_world_to_cell(cam_x));
    const int pcz = gen_chunk_coord(gen_world_to_cell(cam_z));
    unload_far_chunks(pcx, pcz);

    int generated = 0;
    for (int dx = -view_radius; dx <= view_radius && generated < GEN_MAX_CHUNKS_PER_FRAME; dx++) {
        for (int dz = -view_radius; dz <= view_radius && generated < GEN_MAX_CHUNKS_PER_FRAME; dz++) {
            const int cx = pcx + dx, cz = pcz + dz;
            if (gen_find_chunk(cx, cz)) continue;
            if (!load_chunk(cx, cz)) return;
            generated++;
        }
    }
}

int gen_cell_height(int wx, int wz) {
    const int cx = gen_chunk_coord(wx), cz = gen_chunk_coord(wz);
    const Chunk *c = gen_find_chunk(cx, cz);
    return c ? c->height[wx - cx * GEN_CHUNK_SIZE][wz - cz * GEN_CHUNK_SIZE]
             : raw_cell_height(wx, wz);
}

static float height_to_y(int q) {
    return (float)q * GEN_HEIGHT_STEP + GEN_TERRAIN_OFFSET;
}

static float cell_y(int wx, int wz) {
    return height_to_y(gen_cell_height(wx, wz));
}

float gen_sample_height(float x, float z) {
    const float fx = x / GEN_CELL_SIZE, fz = z / GEN_CELL_SIZE;
    const int wx0 = (int)floorf(fx), wz0 = (int)floorf(fz);
    const float tx = fx - (float)wx0, tz = fz - (float)wz0;
    const float hx0 = cell_y(wx0, wz0) * (1.0f - tx) + cell_y(wx0 + 1, wz0) * tx;
    const float hx1 = cell_y(wx0, wz0 + 1) * (1.0f - tx) + cell_y(wx0 + 1, wz0 + 1) * tx;
    return hx0 * (1.0f - tz) + hx1 * tz;
}

float gen_chunk_y(const Chunk *c, int lx, int lz) {
    return height_to_y(c->height[clampi(lx, 0, GEN_CHUNK_SIZE)][clampi(lz, 0, GEN_CHUNK_SIZE)]);
}

int gen_floor_div(int a, int b) {
    int q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) q--;
    return q;
}

int gen_chunk_coord(int cell) { return gen_floor_div(cell, GEN_CHUNK_SIZE); }
int gen_world_to_cell(float w) { return (int)floorf(w / GEN_CELL_SIZE); }
