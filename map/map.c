#include <stdlib.h>

#include "map/map_internal.h"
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
