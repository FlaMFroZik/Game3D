#include <math.h>

#include "map/gen.h"
#include "map/map.h"
#include "physics/coll.h"
#include "physics/terrain.h"

#define COLL_MAP_FLOOR    0.0f
#define COLL_TWO_PI       6.28318530717958647692f
#define COLL_RING_SAMPLES 8

float coll_terrain_height(float x, float z) {
    if (map_is_custom()) return COLL_MAP_FLOOR;
    return gen_sample_height(x, z);
}

float coll_terrain_height_around(float cx, float cz, float radius) {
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

int coll_terrain_point_blocked(float px, float pz, float bottom_y) {
    if (map_is_custom()) return 0;
    const float g = gen_sample_height(px, pz);
    return g > bottom_y + COLL_STEP_HEIGHT + COLL_EPSILON;
}

int coll_terrain_capsule_blocked(float cx, float cz, float feet_y) {
    if (map_is_custom()) return 0;
    if (coll_terrain_point_blocked(cx, cz, feet_y)) return 1;

    for (int i = 0; i < COLL_RING_SAMPLES; i++) {
        const float a = (float)i / (float)COLL_RING_SAMPLES * COLL_TWO_PI;
        const float px = cx + cosf(a) * COLL_RADIUS;
        const float pz = cz + sinf(a) * COLL_RADIUS;
        if (coll_terrain_point_blocked(px, pz, feet_y)) return 1;
    }
    return 0;
}
