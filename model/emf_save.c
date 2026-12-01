#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "model/emf_internal.h"

void emf_free(EmfMesh *mesh) {
    if (!mesh) return;
    free(mesh->points);
    free(mesh->uvs);
    free(mesh->indices);
    memset(mesh, 0, sizeof *mesh);
}

int emf_save(const char *path, const EmfMesh *mesh) {
    if (!path || !mesh || !mesh->points || !mesh->uvs || !mesh->indices
        || mesh->num_points == 0 || mesh->num_indices == 0) {
        return 0;
    }

    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "emf: cannot create '%s'\n", path);
        return 0;
    }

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
