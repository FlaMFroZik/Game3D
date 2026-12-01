#ifndef EMF_INTERNAL_H
#define EMF_INTERNAL_H

/* Внутренние структуры заголовков формата .emf. */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "model/emf.h"

#define EMF_HEADER_V4_SIZE 144u
#define EMF_HEADER_V3_SIZE 80u
#define EMF_MAX_POINTS     4000000u
#define EMF_MAX_INDICES    12000000u

typedef struct {
    char magic[4];
    uint32_t version;
    uint32_t num_points;
    uint32_t num_indices;
    char texture[EMF_NAME_MAX];
} EmfHeaderV3;

typedef struct {
    char magic[4];
    uint32_t version;
    char name[EMF_NAME_MAX];
    char texture[EMF_NAME_MAX];
    uint32_t num_points;
    uint32_t num_indices;
} EmfHeaderV4;

typedef char emf_header_v3_size_check
    [(sizeof(EmfHeaderV3) == EMF_HEADER_V3_SIZE) ? 1 : -1];
typedef char emf_header_v4_size_check
    [(sizeof(EmfHeaderV4) == EMF_HEADER_V4_SIZE) ? 1 : -1];

int emf_read_header(FILE *f, const char *path, EmfHeaderV4 *out, size_t *hdr_size);

#endif /* EMF_INTERNAL_H */
