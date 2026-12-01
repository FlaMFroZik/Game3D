#include <math.h>

#include "physics/coll.h"
#include "physics/physics.h"

static double g_client_ptt_ms = CLIENT_DEFAULT_PTT;
static double g_client_tps    = CLIENT_DEFAULT_TPS;

void client_tick_reset(void) {
    g_client_ptt_ms = CLIENT_DEFAULT_PTT;
    g_client_tps    = 1000.0 / g_client_ptt_ms;
}

double client_tick_update(double ptt_ms) {
    if (!(ptt_ms > 0.0)) ptt_ms = CLIENT_DEFAULT_PTT;
    if (ptt_ms < CLIENT_MIN_PTT_MS) ptt_ms = CLIENT_MIN_PTT_MS;
    if (ptt_ms > CLIENT_MAX_PTT_MS) ptt_ms = CLIENT_MAX_PTT_MS;
    g_client_ptt_ms = ptt_ms;
    g_client_tps = 1000.0 / g_client_ptt_ms;
    return g_client_tps;
}

double client_tps(void)       { return g_client_tps; }
double client_ptt_ms(void)    { return g_client_ptt_ms; }
double client_tick_step(void) { return 1.0 / g_client_tps; }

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

static float feet_y(const Player *p) {
    return p->y - COLL_HEIGHT * 0.5f;
}

static void move_horizontal(Player *p, const PlayerInput *in, float step) {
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

static void move_vertical(Player *p, const PlayerInput *in, float step) {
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

void phys_look(Player *p, float d_yaw, float d_pitch) {
    p->yaw   += d_yaw;
    p->pitch += d_pitch;

    if (p->pitch >  PHYS_PITCH_LIMIT) p->pitch =  PHYS_PITCH_LIMIT;
    if (p->pitch < -PHYS_PITCH_LIMIT) p->pitch = -PHYS_PITCH_LIMIT;
}

void phys_update(Player *p, const PlayerInput *in, double dt) {
    const float step = (float)dt;
    move_horizontal(p, in, step);
    move_vertical(p, in, step);
}
