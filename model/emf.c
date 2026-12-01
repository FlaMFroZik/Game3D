#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "model/emf_internal.h"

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
    if (!f) {
        fprintf(stderr, "emf: cannot open '%s'\n", path);
        return 0;
    }

    EmfHeaderV4 header;
    size_t hdr_size = 0;
    const int ok = emf_read_header(f, path, &header, &hdr_size)
                && read_payload(f, path, &header, mesh);
    fclose(f);

    if (!ok) {
        emf_free(mesh);
        return 0;
    }
    if (mesh->name[0] == '\0') {
        printf("emf: '%s' has no prefab name, the file name is used\n", path);
    }
    return 1;
}
