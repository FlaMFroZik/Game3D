#ifndef MAP_INTERNAL_H
#define MAP_INTERNAL_H

/* Внутренние структуры и функции пакета map/. */

#include <stddef.h>

#include "map/map.h"

typedef struct {
    float min_x, max_x;
    float min_y, max_y;
    float min_z, max_z;
} MapBounds;

typedef struct {
    const Texture *texture;
    float tile;
    MapUvMode uv;
} MapDefaults;

extern char g_map_base_dir[TEXPOOL_PATH_MAX];

int map_add_object(const MapObject *object);
MapBounds map_object_bounds(const MapObject *c);

void map_remember_dir(const char *filename);
const Texture *map_load_texture(const char *name, int line_num);

int map_tokenize(const char *line, char *storage, size_t storage_size,
                 char *tokens[], int max_tokens, int *overflow);
int map_token_is_number(const char *token, float *out);
int map_parse_tile(const char *text, float *out);
const char *map_option_value(const char *token, const char *key);

int map_is_directive(const char *key);
void map_apply_directive(char *tokens[], int count, int line_num, MapDefaults *def);
void map_apply_options(MapObject *obj, char *tokens[], int start, int count, int line_num);

void map_draw_cube(const MapObject *c, const Texture *tex);

#endif /* MAP_INTERNAL_H */
