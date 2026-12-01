#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

void emf_free(EmfMesh *mesh) {
    if (!mesh) return;
    free(mesh->points);
    free(mesh->uvs);
    free(mesh->indices);
    memset(mesh, 0, sizeof *mesh);
}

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

static int read_header(FILE *f, const char *path, EmfHeaderV4 *out, size_t *hdr_size) {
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

static int read_payload(FILE *f, const char *path,
                        const EmfHeaderV4 *header, EmfMesh *mesh) {
    const uint32_t np = header->num_points;
    const uint32_t ni = header->num_indices;

    mesh->points = malloc((size_t)np * 3u * sizeof(float));
    mesh->uvs = malloc((size_t)np * 2u * sizeof(float));
    mesh->indices = malloc((size_t)ni * sizeof(uint32_t));
    if (!mesh->points || !mesh->uvs || !mesh->indices) {
        fprintf(stderr, "emf: out of memory while reading '%s'\n", path);
        return 0;
    }

    if (fread(mesh->points, sizeof(float), (size_t)np * 3u, f) != (size_t)np * 3u ||
        fread(mesh->uvs, sizeof(float), (size_t)np * 2u, f) != (size_t)np * 2u ||
        fread(mesh->indices, sizeof(uint32_t), ni, f) != ni) {
        return 0;
    }

    for (uint32_t i = 0; i < ni; i++) {
        if (mesh->indices[i] >= np) {
            fprintf(stderr, "emf: '%s' has index %u out of %u points\n",
                    path, (unsigned)mesh->indices[i], (unsigned)np);
            return 0;
        }
    }

    mesh->num_points = np;
    mesh->num_indices = ni;
    memcpy(mesh->name, header->name, sizeof mesh->name);
    memcpy(mesh->texture, header->texture, sizeof mesh->texture);
    return 1;
}

int emf_load(const char *path, EmfMesh *mesh) {
    if (!mesh) return 0;
    memset(mesh, 0, sizeof *mesh);
    if (!path || path[0] == '\0') return 0;

    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "emf: cannot open '%s'\n", path); return 0; }

    EmfHeaderV4 header;
    size_t hdr_size = 0;
    const int ok = read_header(f, path, &header, &hdr_size)
                && read_payload(f, path, &header, mesh);
    fclose(f);

    if (!ok) { emf_free(mesh); return 0; }
    if (mesh->name[0] == '\0') {
        printf("emf: '%s' has no prefab name, the file name is used\n", path);
    }
    return 1;
}

int emf_save(const char *path, const EmfMesh *mesh) {
    if (!path || !mesh || !mesh->points || !mesh->uvs || !mesh->indices
        || mesh->num_points == 0 || mesh->num_indices == 0) {
        return 0;
    }

    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "emf: cannot create '%s'\n", path); return 0; }

    EmfHeaderV4 header;
    memset(&header, 0, sizeof header);
    memcpy(header.magic, EMF_MAGIC, 4);
    header.version = EMF_VERSION;
    header.num_points = mesh->num_points;
    header.num_indices = mesh->num_indices;
    strncpy(header.name, mesh->name, EMF_NAME_MAX - 1);
    strncpy(header.texture, mesh->texture, EMF_NAME_MAX - 1);

    int ok = fwrite(&header, sizeof header, 1, f) == 1
          && fwrite(mesh->points, sizeof(float),
                    (size_t)mesh->num_points * 3u, f) == (size_t)mesh->num_points * 3u
          && fwrite(mesh->uvs, sizeof(float),
                    (size_t)mesh->num_points * 2u, f) == (size_t)mesh->num_points * 2u
          && fwrite(mesh->indices, sizeof(uint32_t),
                    mesh->num_indices, f) == mesh->num_indices;

    if (fclose(f) != 0) ok = 0;
    if (!ok) fprintf(stderr, "emf: cannot write '%s'\n", path);
    return ok;
}
