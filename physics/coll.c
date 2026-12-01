#include <math.h>

#include "map/gen.h"
#include "map/map.h"
#include "physics/coll.h"

#define COLL_MAP_FLOOR    0.0f
#define COLL_TWO_PI       6.28318530717958647692f
#define COLL_RING_SAMPLES 8

static float g_feet_y = 0.0f;

void coll_set_feet_y(float feet_y) {
    g_feet_y = feet_y;
}

static float terrain_height(float x, float z) {
    if (map_is_custom()) return COLL_MAP_FLOOR;
    return gen_sample_height(x, z);
}

static float terrain_height_around(float cx, float cz, float radius) {
    if (map_is_custom()) return COLL_MAP_FLOOR;

    float highest = gen_sample_height(cx, cz);
    for (int i = 0; i < COLL_RING_SAMPLES; i++) {
        const float a = (float)i / (float)COLL_RING_SAMPLES * COLL_TWO_PI;
        const float px = cx + cosf(a) * radius;
        const float pz = cz + sinf(a) * radius;
        const float h = gen_sample_height(px, pz);
        if (h > highest) highest = h;
    }
    return highest;
}

static int terrain_point_blocked(float px, float pz, float bottom_y) {
    if (map_is_custom()) return 0;
    const float g = gen_sample_height(px, pz);
    return g > bottom_y + COLL_STEP_HEIGHT + COLL_EPSILON;
}

static int terrain_capsule_blocked(float cx, float cz, float feet_y) {
    if (map_is_custom()) return 0;
    if (terrain_point_blocked(cx, cz, feet_y)) return 1;

    for (int i = 0; i < COLL_RING_SAMPLES; i++) {
        const float a = (float)i / (float)COLL_RING_SAMPLES * COLL_TWO_PI;
        const float px = cx + cosf(a) * COLL_RADIUS;
        const float pz = cz + sinf(a) * COLL_RADIUS;
        if (terrain_point_blocked(px, pz, feet_y)) return 1;
    }
    return 0;
}

float coll_ground_height(float x, float z) {
    return map_ground_height(x, z, g_feet_y, terrain_height(x, z));
}

float coll_player_ground_height(float cx, float cz) {
    return map_cylinder_ground_height(cx, cz, COLL_RADIUS, g_feet_y,
                                      terrain_height_around(cx, cz, COLL_RADIUS));
}

float coll_ceiling_height(float x, float z) {
    return map_ceiling_height(x, z, g_feet_y);
}

float coll_player_ceiling_height(float cx, float cz) {
    return map_cylinder_ceiling_height(cx, cz, COLL_RADIUS, g_feet_y);
}

int coll_point_blocked(float px, float pz, float bottom_y) {
    if (terrain_point_blocked(px, pz, bottom_y)) return 1;
    return map_point_blocked(px, pz, bottom_y);
}

int coll_capsule_blocked(float cx, float cz, float feet_y) {
    if (terrain_capsule_blocked(cx, cz, feet_y)) return 1;
    return map_capsule_blocked(cx, cz, feet_y);
}

void coll_move(float *x, float *z, float dx, float dz, float feet_y) {
    const float nx = *x + dx;
    const float nz = *z + dz;
    if (!coll_capsule_blocked(nx, nz, feet_y)) {
        *x = nx;
        *z = nz;
        return;
    }
    if (dx != 0.0f && !coll_capsule_blocked(*x + dx, *z, feet_y)) *x += dx;
    if (dz != 0.0f && !coll_capsule_blocked(*x, *z + dz, feet_y)) *z += dz;
}
