#ifndef MAP_H
#define MAP_H

#include <stddef.h>

#include "model/prefab.h"
#include "render/prim.h"
#include "render/texpool.h"

/* Как текстура куба ложится на его грани. */
typedef enum {
    MAP_UV_TILE = 0,
    MAP_UV_STRETCH
} MapUvMode;

/* Объект карты: префаб (модель), поставленный в параллелепипед AABB мира. */
typedef struct {
    float x, y, z;
    float sx, sy, sz;
    const Prefab *prefab;
    const Texture *texture;
    float tile;
    MapUvMode uv;
} MapObject;

typedef struct {
    MapObject *objects;
    size_t count;
    size_t capacity;
    int is_loaded;
    TexPool textures;
} Map;

extern Map g_map;

/* Загрузка карты из текстового файла (.tfm / .map / .txt). */
int map_load(const char *filename);
void map_init(void);
void map_free(void);
int map_is_custom(void);

/* Отрисовка всех объектов карты. */
void map_render(const Texture *fallback);

/* Коллизии и запросы высоты по объектам карты. */
int map_point_blocked(float px, float pz, float bottom_y);
int map_capsule_blocked(float cx, float cz, float feet_y);
float map_ground_height(float px, float pz, float current_feet_y, float default_y);
float map_cylinder_ground_height(float cx, float cz, float radius,
                                 float current_feet_y, float default_y);
float map_ceiling_height(float px, float pz, float current_feet_y);
float map_cylinder_ceiling_height(float cx, float cz, float radius,
                                  float current_feet_y);

#endif /* MAP_H */
