#include <stdio.h>
#include <string.h>

#include "model/emf_internal.h"

static size_t payload_size(uint32_t num_points, uint32_t num_indices) {
    const size_t points = (size_t)num_points * 3u * sizeof(float);
    const size_t uvs = (size_t)num_points * 2u * sizeof(float);
    const size_t indices = (size_t)num_indices * sizeof(uint32_t);
    return points + uvs + indices;
}

static long file_size(FILE *f) {
    if (fseek(f, 0, SEEK_END) != 0) return 0;
    const long size = ftell(f);
    return (size < 0) ? 0 : size;
}

int emf_read_header(FILE *f, const char *path, EmfHeaderV4 *out, size_t *hdr_size) {
    memset(out, 0, sizeof *out);
    *hdr_size = EMF_HEADER_V4_SIZE;

    if (fread(out->magic, 1, 4, f) != 4 ||
        fread(&out->version, sizeof out->version, 1, f) != 1) {
        return 0;
    }
    if (memcmp(out->magic, EMF_MAGIC, 4) != 0) {
        fprintf(stderr, "emf: '%s' is not an EMF file\n", path);
        return 0;
    }

    int ok = 0;
    if (out->version == EMF_VERSION) {
        ok = fread(out->name, 1, EMF_NAME_MAX, f) == EMF_NAME_MAX
          && fread(out->texture, 1, EMF_NAME_MAX, f) == EMF_NAME_MAX
          && fread(&out->num_points, sizeof out->num_points, 1, f) == 1
          && fread(&out->num_indices, sizeof out->num_indices, 1, f) == 1;
    } else if (out->version == 3) {
        *hdr_size = EMF_HEADER_V3_SIZE;
        ok = fread(&out->num_points, sizeof out->num_points, 1, f) == 1
          && fread(&out->num_indices, sizeof out->num_indices, 1, f) == 1
          && fread(out->texture, 1, EMF_NAME_MAX, f) == EMF_NAME_MAX;
    } else {
        fprintf(stderr, "emf: '%s' has unsupported version %u\n", path, (unsigned)out->version);
        return 0;
    }
    if (!ok) return 0;

    out->name[EMF_NAME_MAX - 1] = '\0';
    out->texture[EMF_NAME_MAX - 1] = '\0';

    if (out->num_points == 0 || out->num_indices == 0 ||
        out->num_points > EMF_MAX_POINTS || out->num_indices > EMF_MAX_INDICES ||
        out->num_indices % 3u != 0u) {
        fprintf(stderr, "emf: '%s' has invalid counts (%u points, %u indices)\n",
                path, (unsigned)out->num_points, (unsigned)out->num_indices);
        return 0;
    }

    const size_t expected = *hdr_size + payload_size(out->num_points, out->num_indices);
    const long actual = file_size(f);
    if (actual <= 0 || (size_t)actual < expected) {
        fprintf(stderr, "emf: '%s' is truncated (%ld bytes, expected %lu)\n",
                path, actual, (unsigned long)expected);
        return 0;
    }
    return fseek(f, (long)*hdr_size, SEEK_SET) == 0;
}
