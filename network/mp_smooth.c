#include <math.h>
#include <string.h>

#include "network/multiplayer.h"
#include "physics/physics.h"

#define MP_MATCH_RADIUS_SQ   25.0f   /* макс. квадрат смещения между снимками (5 м) */
#define MP_MAX_EXTRAP_SEC    0.25    /* предел экстраполяции при задержке пакета */
#define MP_STALE_TRACK_SEC   0.50    /* время жизни трека без новых снимков */
#define MP_MAX_SPEED         32.0f   /* отсечение скачков скорости при телепорте */

static float dist_sq(const MultiplayerRemotePlayer *a, const MultiplayerRemotePlayer *b) {
    const float dx = a->x - b->x, dy = a->y - b->y, dz = a->z - b->z;
    return dx * dx + dy * dy + dz * dz;
}

static MultiplayerRemotePlayer eval_track(const MultiplayerSmoothTrack *t, double render_time) {
    if (t->snapshots < 2 || t->curr_time <= t->prev_time) return t->curr;

    if (render_time <= t->curr_time) {
        const double span = t->curr_time - t->prev_time;
        double u = (span > 1e-6) ? (render_time - t->prev_time) / span : 1.0;
        if (u < 0.0) u = 0.0;
        if (u > 1.0) u = 1.0;
        const float f = (float)u;

        MultiplayerRemotePlayer out;
        out.x = t->prev.x + (t->curr.x - t->prev.x) * f;
        out.y = t->prev.y + (t->curr.y - t->prev.y) * f;
        out.z = t->prev.z + (t->curr.z - t->prev.z) * f;
        out.look_x = t->prev.look_x + (t->curr.look_x - t->prev.look_x) * f;
        out.look_y = t->prev.look_y + (t->curr.look_y - t->prev.look_y) * f;
        out.look_z = t->prev.look_z + (t->curr.look_z - t->prev.look_z) * f;
        const float len = sqrtf(out.look_x * out.look_x + out.look_y * out.look_y + out.look_z * out.look_z);
        if (len > 1e-6f) { out.look_x /= len; out.look_y /= len; out.look_z /= len; }
        return out;
    }

    double over = render_time - t->curr_time;
    if (over > MP_MAX_EXTRAP_SEC) over = MP_MAX_EXTRAP_SEC;
    const float dt = (float)over;

    MultiplayerRemotePlayer out = t->curr;
    out.x += t->vx * dt;
    out.y += t->vy * dt;
    out.z += t->vz * dt;
    return out;
}

void multiplayer_smooth_reset(MultiplayerClient *c) {
    if (!c) return;
    memset(c->tracks, 0, sizeof c->tracks);
    memset(c->smooth_players, 0, sizeof c->smooth_players);
    c->smooth_player_count = 0;
}

static void update_track(MultiplayerSmoothTrack *t, const MultiplayerRemotePlayer *snap, double now) {
    const double interval = client_tick_step();
    const double render_time = now - interval;

    if (!t->active) {
        t->active = 1;
        t->snapshots = 1;
        t->prev = t->curr = *snap;
        t->vx = t->vy = t->vz = 0.0f;
        t->prev_time = t->curr_time = now;
        return;
    }

    const MultiplayerRemotePlayer shown = eval_track(t, render_time);
    const double dt = now - t->curr_time;
    if (dt > 1e-4) {
        float vx = (snap->x - t->curr.x) / (float)dt;
        float vy = (snap->y - t->curr.y) / (float)dt;
        float vz = (snap->z - t->curr.z) / (float)dt;
        const float sp = sqrtf(vx * vx + vy * vy + vz * vz);
        if (sp > MP_MAX_SPEED) { vx = vy = vz = 0.0f; }
        t->vx = vx; t->vy = vy; t->vz = vz;
    }

    t->prev = shown;
    t->prev_time = (render_time < now) ? render_time : (now - interval);
    t->curr = *snap;
    t->curr_time = now;
    if (t->snapshots < 2) t->snapshots = 2;
}

void multiplayer_smooth_ingest(MultiplayerClient *c, double now) {
    int used_track[MULTIPLAYER_MAX_REMOTE_PLAYERS] = {0};
    int matched_snap[MULTIPLAYER_MAX_REMOTE_PLAYERS] = {0};

    for (int s = 0; s < c->remote_player_count; s++) {
        const MultiplayerRemotePlayer *snap = &c->remote_players[s];
        int best = -1;
        float best_d2 = MP_MATCH_RADIUS_SQ;

        for (int i = 0; i < MULTIPLAYER_MAX_REMOTE_PLAYERS; i++) {
            if (!c->tracks[i].active || used_track[i]) continue;
            const MultiplayerRemotePlayer pred = eval_track(&c->tracks[i], now);
            const float d2 = dist_sq(&pred, snap);
            if (d2 < best_d2) { best_d2 = d2; best = i; }
        }
        if (best >= 0) {
            used_track[best] = 1;
            matched_snap[s] = 1;
            update_track(&c->tracks[best], snap, now);
        }
    }

    for (int i = 0; i < MULTIPLAYER_MAX_REMOTE_PLAYERS; i++) {
        if (!used_track[i]) c->tracks[i].active = 0;
    }

    for (int s = 0; s < c->remote_player_count; s++) {
        if (matched_snap[s]) continue;
        for (int i = 0; i < MULTIPLAYER_MAX_REMOTE_PLAYERS; i++) {
            if (!c->tracks[i].active) {
                update_track(&c->tracks[i], &c->remote_players[s], now);
                break;
            }
        }
    }
}

const MultiplayerRemotePlayer *multiplayer_sample_remote_players(
    MultiplayerClient *c, double now, int *count) {
    const double render_time = now - client_tick_step();
    int out_count = 0;

    for (int i = 0; i < MULTIPLAYER_MAX_REMOTE_PLAYERS; i++) {
        MultiplayerSmoothTrack *t = &c->tracks[i];
        if (!t->active) continue;
        if (now - t->curr_time > MP_STALE_TRACK_SEC) { t->active = 0; continue; }
        if (out_count < MULTIPLAYER_MAX_REMOTE_PLAYERS) {
            c->smooth_players[out_count++] = eval_track(t, render_time);
        }
    }

    c->smooth_player_count = out_count;
    if (count) *count = out_count;
    return c->smooth_players;
}
