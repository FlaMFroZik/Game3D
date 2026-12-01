#include <math.h>

#include "map/gen.h"
#include "map/gen_noise.h"

#define GEN_MAX_HEIGHT_Q    (GEN_MAX_HEIGHT * GEN_HEIGHT_SUBDIV)
#define GEN_TERRACE_Q       (GEN_TERRACE_STEP * GEN_HEIGHT_SUBDIV)
#define GEN_TERRACE_ROUGH_Q (GEN_TERRACE_ROUGH * GEN_HEIGHT_SUBDIV)

_Static_assert(GEN_MAX_HEIGHT_Q <= 255, "высота не влезает в GenHeight");

static uint32_t gen_seed;

void gen_noise_set_seed(uint32_t seed) {
    gen_seed = seed;
}

int gen_clamp_int(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static float clamp01(float v) {
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

static uint32_t hash2(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + gen_seed;
    h ^= h >> 13;
    h *= 1274126177u;
    h ^= h >> 16;
    return h;
}

static float hash01(int x, int y) {
    return (float)(hash2(x, y) >> 8) * (1.0f / 16777216.0f);
}

static float smooth01(float t) {
    return t * t * t * (t * (6.0f * t - 15.0f) + 10.0f);
}

static float value_noise(float x, float y) {
    const int x0 = (int)floorf(x);
    const int y0 = (int)floorf(y);
    const float tx = smooth01(x - (float)x0);
    const float ty = smooth01(y - (float)y0);
    const float n00 = hash01(x0,     y0);
    const float n10 = hash01(x0 + 1, y0);
    const float n01 = hash01(x0,     y0 + 1);
    const float n11 = hash01(x0 + 1, y0 + 1);
    const float nx0 = n00 + (n10 - n00) * tx;
    const float nx1 = n01 + (n11 - n01) * tx;
    return nx0 + (nx1 - nx0) * ty;
}

static float terrain_shape(int wx, int wz) {
    const float fx = (float)wx;
    const float fz = (float)wz;
    const float s = 1.0f / GEN_NOISE_SCALE;

    float n = value_noise(fx * s,          fz * s)
            + 0.45f * value_noise(fx * 2.0f * s, fz * 2.0f * s)
            + 0.20f * value_noise(fx * 4.0f * s, fz * 4.0f * s);
    n *= 1.0f / 1.65f;

    const float hill = smooth01(clamp01((n - GEN_PLAINS_CUTOFF) * GEN_PLAINS_GAIN));
    const float m = value_noise(fx * (0.5f * s) + 41.3f, fz * (0.5f * s) - 17.7f);
    const float relief = GEN_RELIEF_FLOOR + (1.0f - GEN_RELIEF_FLOOR) *
                         smooth01(clamp01((m - 0.35f) * (1.0f / 0.5f)));

    float base = value_noise(fx * (0.8f * s) - 83.1f, fz * (0.8f * s) + 29.7f)
               + 0.5f * value_noise(fx * 1.6f * s + 13.0f, fz * 1.6f * s - 61.0f);
    base = clamp01(base * (1.0f / 1.5f));

    return (float)GEN_PLAIN_ROUGH * base
         + hill * relief * (float)(GEN_MAX_HEIGHT - GEN_PLAIN_ROUGH);
}

int gen_noise_cell_height(int wx, int wz) {
    int q = (int)(terrain_shape(wx, wz) * (float)GEN_HEIGHT_SUBDIV + 0.5f);
    if (GEN_TERRACE_Q > 1) {
        q -= q % GEN_TERRACE_Q;
        q += (int)(hash01(wx, wz) * (float)(2 * GEN_TERRACE_ROUGH_Q + 1))
           - GEN_TERRACE_ROUGH_Q;
    }
    return gen_clamp_int(q, 0, GEN_MAX_HEIGHT_Q);
}
