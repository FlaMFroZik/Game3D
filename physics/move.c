#include <math.h>

#include "physics/coll.h"
#include "physics/move.h"

static float feet_y(const Player *p) {
    return p->y - COLL_HEIGHT * 0.5f;
}

void phys_move_horizontal(Player *p, const PlayerInput *in, float step) {
    const float dir_x =  sinf(p->yaw);
    const float dir_z = -cosf(p->yaw);
    const float right_x = -dir_z;
    const float right_z =  dir_x;

    float move = PHYS_MOVE_SPEED * step;
    float dx = (in->forward * dir_x + in->strafe * right_x) * move;
    float dz = (in->forward * dir_z + in->strafe * right_z) * move;
    if (in->run) {
        dx *= PHYS_RUN_FACTOR;
        dz *= PHYS_RUN_FACTOR;
    }

    coll_move(&p->x, &p->z, dx, dz, feet_y(p));
}

void phys_move_vertical(Player *p, const PlayerInput *in, float step) {
    const float cur_feet = feet_y(p);
    coll_set_feet_y(cur_feet);

    const float ground_y = coll_player_ground_height(p->x, p->z);
    const float ceiling_y = coll_player_ceiling_height(p->x, p->z);

    const float target_y = ground_y + COLL_HEIGHT * 0.5f;
    const float max_y = ceiling_y - COLL_HEIGHT * 0.5f;
    const int on_ground = (fabsf(p->y - target_y) < COLL_EPSILON);

    p->vel_y = on_ground ? 0.0f : (p->vel_y + PHYS_GRAVITY * step);
    float next_y = p->y + p->vel_y * step;

    if (next_y <= target_y) {
        next_y = target_y;
        if (p->vel_y < 0.0f) p->vel_y = 0.0f;
        if (in->jump && target_y < max_y - COLL_EPSILON) {
            p->vel_y = PHYS_JUMP_FORCE;
            next_y = target_y + p->vel_y * step;
        }
    } else if (on_ground && in->jump && target_y < max_y - COLL_EPSILON) {
        p->vel_y = PHYS_JUMP_FORCE;
        next_y = p->y + p->vel_y * step;
    }

    if (next_y >= max_y) {
        next_y = max_y;
        if (p->vel_y > 0.0f) p->vel_y = 0.0f;
    }
    if (next_y < target_y) next_y = target_y;

    p->y = next_y;
}
