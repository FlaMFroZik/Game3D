#include <math.h>

#include "physics/move.h"
#include "physics/physics.h"

void phys_init(Player *p) {
    p->x = 0.0f;
    p->y = PHYS_START_Y;
    p->z = 0.0f;
    p->yaw = 0.0f;
    p->pitch = PHYS_START_PITCH;
    p->vel_y = 0.0f;
}

void phys_view_dir(const Player *p, float *dx, float *dy, float *dz) {
    const float cp = cosf(p->pitch);
    *dx = sinf(p->yaw) * cp;
    *dy = sinf(p->pitch);
    *dz = -cosf(p->yaw) * cp;
}

void phys_look(Player *p, float d_yaw, float d_pitch) {
    p->yaw   += d_yaw;
    p->pitch += d_pitch;

    if (p->pitch >  PHYS_PITCH_LIMIT) p->pitch =  PHYS_PITCH_LIMIT;
    if (p->pitch < -PHYS_PITCH_LIMIT) p->pitch = -PHYS_PITCH_LIMIT;
}

void phys_update(Player *p, const PlayerInput *in, double dt) {
    const float step = (float)dt;

    phys_move_horizontal(p, in, step);
    phys_move_vertical(p, in, step);
}
