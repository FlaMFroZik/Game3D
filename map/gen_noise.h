#ifndef GEN_NOISE_H
#define GEN_NOISE_H

/* Шум и форма процедурного рельефа. */

#include <stdint.h>

void gen_noise_set_seed(uint32_t seed);
int gen_noise_cell_height(int wx, int wz);
int gen_clamp_int(int v, int lo, int hi);

#endif /* GEN_NOISE_H */
