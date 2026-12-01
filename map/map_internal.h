#ifndef MAP_INTERNAL_H
#define MAP_INTERNAL_H

/* Внутренние структуры и функции пакета map/. */

#include "map/map.h"

typedef struct {
    float min_x, max_x;
    float min_y, max_y;
    float min_z, max_z;
} MapBounds;

extern char g_map_base_dir[TEXPOOL_PATH_MAX];

int map_add_object(const MapObject *object);
MapBounds map_object_bounds(const MapObject *c);

#endif /* MAP_INTERNAL_H */
