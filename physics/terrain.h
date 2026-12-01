#ifndef PHYSICS_TERRAIN_H
#define PHYSICS_TERRAIN_H

/* Запросы высоты и препятствий процедурного рельефа для коллизий игрока. */

float coll_terrain_height(float x, float z);
float coll_terrain_height_around(float cx, float cz, float radius);
int coll_terrain_point_blocked(float px, float pz, float bottom_y);
int coll_terrain_capsule_blocked(float cx, float cz, float feet_y);

#endif /* PHYSICS_TERRAIN_H */
