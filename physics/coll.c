#include "map/map.h"
#include "physics/coll.h"
#include "physics/terrain.h"

static float g_feet_y = 0.0f;

void coll_set_feet_y(float feet_y) {
    g_feet_y = feet_y;
}

float coll_ground_height(float x, float z) {
    const float base = coll_terrain_height(x, z);
    return map_ground_height(x, z, g_feet_y, base);
}

float coll_player_ground_height(float cx, float cz) {
    const float base = coll_terrain_height_around(cx, cz, COLL_RADIUS);
    return map_cylinder_ground_height(cx, cz, COLL_RADIUS, g_feet_y, base);
}

float coll_ceiling_height(float x, float z) {
    return map_ceiling_height(x, z, g_feet_y);
}

float coll_player_ceiling_height(float cx, float cz) {
    return map_cylinder_ceiling_height(cx, cz, COLL_RADIUS, g_feet_y);
}

int coll_point_blocked(float px, float pz, float bottom_y) {
    if (coll_terrain_point_blocked(px, pz, bottom_y)) return 1;
    return map_point_blocked(px, pz, bottom_y);
}

int coll_capsule_blocked(float cx, float cz, float feet_y) {
    if (coll_terrain_capsule_blocked(cx, cz, feet_y)) return 1;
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
    if (dx != 0.0f && !coll_capsule_blocked(*x + dx, *z, feet_y)) {
        *x += dx;
    }
    if (dz != 0.0f && !coll_capsule_blocked(*x, *z + dz, feet_y)) {
        *z += dz;
    }
}
