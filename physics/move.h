#ifndef PHYSICS_MOVE_H
#define PHYSICS_MOVE_H

/* Горизонтальный и вертикальный шаг перемещения игрока. */

#include "physics/physics.h"

void phys_move_horizontal(Player *p, const PlayerInput *in, float step);
void phys_move_vertical(Player *p, const PlayerInput *in, float step);

#endif /* PHYSICS_MOVE_H */
