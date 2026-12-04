#include <math.h>

#include "physics/coll.h"
#include "physics/physics.h"

static double g_ping_samples[CLIENT_PING_WINDOW];
static int    g_ping_count  = 0;
static int    g_ping_cursor = 0;
static double g_last_ping   = 0.0;
static double g_client_ptt  = CLIENT_DEFAULT_PTT;
static double g_client_tps  = CLIENT_DEFAULT_TPS;

static double clamp_ptt(double ptt_ms) {
    if (!(ptt_ms > 0.0)) return CLIENT_DEFAULT_PTT;
    if (ptt_ms < CLIENT_MIN_PTT_MS) return CLIENT_MIN_PTT_MS;
    if (ptt_ms > CLIENT_MAX_PTT_MS) return CLIENT_MAX_PTT_MS;
    return ptt_ms;
}

void client_tick_reset(void) {
    g_ping_count = g_ping_cursor = 0;
    g_last_ping  = 0.0;
    g_client_ptt = CLIENT_DEFAULT_PTT;
    g_client_tps = 1000.0 / g_client_ptt;
}

void client_ping_push(double ping_ms) {
    if (!(ping_ms > 0.0)) return;
    g_last_ping = ping_ms;
    g_ping_samples[g_ping_cursor] = clamp_ptt(ping_ms);
    g_ping_cursor = (g_ping_cursor + 1) % CLIENT_PING_WINDOW;
    if (g_ping_count < CLIENT_PING_WINDOW) g_ping_count++;
    (void)client_tick_update(ping_ms);
}

double client_tick_update(double fallback_ptt_ms) {
    if (g_ping_count > 0) {
        double sum_tps = 0.0;
        for (int i = 0; i < g_ping_count; i++) {
            sum_tps += 1000.0 / g_ping_samples[i];
        }
        g_client_tps = sum_tps / (double)g_ping_count;
        g_client_ptt = 1000.0 / g_client_tps;
        return g_client_tps;
    }
    g_client_ptt = clamp_ptt(fallback_ptt_ms);
    g_client_tps = 1000.0 / g_client_ptt;
    return g_client_tps;
}

double client_tps(void)       { return g_client_tps; }
double client_ptt_ms(void)    { return g_client_ptt; }
double client_ping_ms(void)   { return g_last_ping; }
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

Player phys_lerp_player(const Player *prev, const Player *curr, double alpha) {
    const float t = (alpha < 0.0) ? 0.0f : ((alpha > 1.0) ? 1.0f : (float)alpha);
    Player out = *curr;
    out.x = prev->x + (curr->x - prev->x) * t;
    out.y = prev->y + (curr->y - prev->y) * t;
    out.z = prev->z + (curr->z - prev->z) * t;
    return out;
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
