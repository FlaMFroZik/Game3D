#include <math.h>
#include <stdlib.h>

#include "map/map_internal.h"
#include "physics/coll.h"
#include "render/texpool.h"

Map g_map = {0};
char g_map_base_dir[TEXPOOL_PATH_MAX];

void map_init(void) {
    free(g_map.objects);
    g_map.objects = NULL;
    g_map.count = 0;
    g_map.capacity = 0;
    g_map.is_loaded = 0;

    texpool_free(&g_map.textures);
    g_map_base_dir[0] = '\0';
}

void map_free(void) {
    map_init();
}

int map_is_custom(void) {
    return g_map.is_loaded;
}

int map_add_object(const MapObject *object) {
    if (g_map.count >= g_map.capacity) {
        const size_t new_cap = (g_map.capacity == 0) ? 16 : g_map.capacity * 2;
        MapObject *grown = realloc(g_map.objects, new_cap * sizeof(MapObject));
        if (!grown) return 0;
        g_map.objects = grown;
        g_map.capacity = new_cap;
    }

    g_map.objects[g_map.count++] = *object;
    return 1;
}

static void ordered(float a, float b, float *lo, float *hi) {
    *lo = (a < b) ? a : b;
    *hi = (a < b) ? b : a;
}

MapBounds map_object_bounds(const MapObject *c) {
    MapBounds b;
    ordered(c->x, c->x + c->sx, &b.min_x, &b.max_x);
    ordered(c->y, c->y + c->sy, &b.min_y, &b.max_y);
    ordered(c->z, c->z + c->sz, &b.min_z, &b.max_z);
    return b;
}

static float clampf(float v, float min, float max) {
    return (v < min) ? min : ((v > max) ? max : v);
}

static float footprint_dist_sq(const MapBounds *b, float x, float z) {
    const float dx = x - clampf(x, b->min_x, b->max_x);
    const float dz = z - clampf(z, b->min_z, b->max_z);
    return dx * dx + dz * dz;
}

static int blocks_body(const MapBounds *b, float feet_y) {
    const int overlaps = feet_y + COLL_HEIGHT > b->min_y + COLL_EPSILON
                      && feet_y < b->max_y - COLL_EPSILON;
    const int too_high = b->max_y - feet_y > COLL_STEP_HEIGHT
                      || feet_y < b->min_y - COLL_EPSILON;
    return overlaps && too_high;
}

int map_point_blocked(float px, float pz, float bottom_y) {
    if (!g_map.is_loaded) return 0;

    const float gh = map_ground_height(px, pz, bottom_y, 0.0f);
    const float ch = map_ceiling_height(px, pz, bottom_y);
    if (gh + COLL_HEIGHT > ch + COLL_EPSILON) return 1;

    for (size_t i = 0; i < g_map.count; i++) {
        const MapBounds b = map_object_bounds(&g_map.objects[i]);
        const int inside = px >= b.min_x && px <= b.max_x
                        && pz >= b.min_z && pz <= b.max_z;
        if (inside && blocks_body(&b, bottom_y)) return 1;
    }
    return 0;
}

int map_capsule_blocked(float cx, float cz, float feet_y) {
    if (!g_map.is_loaded) return 0;

    const float gh = map_cylinder_ground_height(cx, cz, COLL_RADIUS, feet_y, 0.0f);
    const float ch = map_cylinder_ceiling_height(cx, cz, COLL_RADIUS, feet_y);
    if (gh + COLL_HEIGHT > ch + COLL_EPSILON) return 1;

    const float eff_feet = fmaxf(feet_y, gh);
    if (eff_feet + COLL_HEIGHT > ch + COLL_EPSILON) return 1;

    for (size_t i = 0; i < g_map.count; i++) {
        const MapBounds b = map_object_bounds(&g_map.objects[i]);
        if (footprint_dist_sq(&b, cx, cz) < COLL_RADIUS * COLL_RADIUS) {
            if (blocks_body(&b, feet_y) || blocks_body(&b, eff_feet)) return 1;
        }
    }
    return 0;
}

float map_cylinder_ground_height(float cx, float cz, float radius,
                                 float current_feet_y, float default_y) {
    if (!g_map.is_loaded) return default_y;

    const float max_ground = current_feet_y + COLL_STEP_HEIGHT + COLL_EPSILON;
    float highest = default_y;
    int found = 0;

    for (size_t i = 0; i < g_map.count; i++) {
        const MapBounds b = map_object_bounds(&g_map.objects[i]);
        if (footprint_dist_sq(&b, cx, cz) <= radius * radius && b.max_y <= max_ground) {
            if (!found || b.max_y > highest) { highest = b.max_y; found = 1; }
        }
    }
    return found ? highest : default_y;
}

float map_ground_height(float px, float pz, float current_feet_y, float default_y) {
    return map_cylinder_ground_height(px, pz, 0.0f, current_feet_y, default_y);
}

float map_cylinder_ceiling_height(float cx, float cz, float radius, float current_feet_y) {
    if (!g_map.is_loaded) return INFINITY;

    const float min_ceiling = current_feet_y + COLL_EPSILON;
    float lowest = INFINITY;

    for (size_t i = 0; i < g_map.count; i++) {
        const MapBounds b = map_object_bounds(&g_map.objects[i]);
        if (footprint_dist_sq(&b, cx, cz) <= radius * radius
            && b.min_y >= min_ceiling && b.min_y < lowest) {
            lowest = b.min_y;
        }
    }
    return lowest;
}

float map_ceiling_height(float px, float pz, float current_feet_y) {
    return map_cylinder_ceiling_height(px, pz, 0.0f, current_feet_y);
}
