#include <stdio.h>
#include <stdlib.h>

#include "map/list.h"
#include "model/prefab_internal.h"

static void mesh_bounds(const EmfMesh *mesh, Prefab *p) {
    p->min_x = p->max_x = mesh->points[0];
    p->min_y = p->max_y = mesh->points[1];
    p->min_z = p->max_z = mesh->points[2];
    for (uint32_t i = 1; i < mesh->num_points; i++) {
        const float x = mesh->points[i * 3], y = mesh->points[i * 3 + 1], z = mesh->points[i * 3 + 2];
        if (x < p->min_x) p->min_x = x;
        if (x > p->max_x) p->max_x = x;
        if (y < p->min_y) p->min_y = y;
        if (y > p->max_y) p->max_y = y;
        if (z < p->min_z) p->min_z = z;
        if (z > p->max_z) p->max_z = z;
    }
}

static const Texture *load_prefab_texture(const char *model_path, const char *tex_name) {
    if (!tex_name || tex_name[0] == '\0') return NULL;
    char dir[PREFAB_PATH_MAX], path[PREFAB_PATH_MAX];
    prefab_directory_of(model_path, dir, sizeof dir);

    if (prefab_path_is_absolute(tex_name)) {
        return prefab_probe_file("", tex_name, path, sizeof path) ? texpool_get(&g_prefab_textures, path) : NULL;
    }
    if (!prefab_probe_file(dir, tex_name, path, sizeof path) &&
        !prefab_probe_file(map_list_game_dir(), tex_name, path, sizeof path) &&
        !prefab_probe_file("", tex_name, path, sizeof path)) {
        fprintf(stderr, "Warning: model '%s': cannot find texture '%s'\n", model_path, tex_name);
        return NULL;
    }
    const Texture *tex = texpool_get(&g_prefab_textures, path);
    if (!tex) fprintf(stderr, "Warning: model '%s': cannot load texture '%s'\n", model_path, path);
    return tex;
}

Prefab *prefab_load_file(const char *path, const char *requested) {
    EmfMesh mesh;
    if (!emf_load(path, &mesh)) return NULL;
    Prefab *p = calloc(1, sizeof(Prefab));
    if (!p) { emf_free(&mesh); return NULL; }

    if (mesh.name[0]) prefab_copy_text(p->name, sizeof p->name, mesh.name);
    else if (requested && requested[0]) prefab_copy_text(p->name, sizeof p->name, requested);
    else {
        prefab_base_name(path, p->name, sizeof p->name);
        if (!p->name[0]) prefab_copy_text(p->name, sizeof p->name, PREFAB_BUILTIN_CUBE);
    }

    p->mesh = mesh;
    prefab_copy_text(p->file, sizeof p->file, path);
    mesh_bounds(&p->mesh, p);
    p->texture = load_prefab_texture(path, p->mesh.texture);
    prefab_add_entry(p);
    if (requested && requested[0] && !prefab_same_name(requested, p->name))
        prefab_add_name(requested, p);
    return p;
}

const Prefab *prefab_get(const char *name, const char *base_dir) {
    if (!name || name[0] == '\0') return NULL;
    prefab_init();
    const Prefab *known = prefab_find(name);
    if (known) return known;

    char path[PREFAB_PATH_MAX];
    if (!prefab_find_file(name, base_dir, path, sizeof path)) {
        fprintf(stderr, "Warning: prefab '%s' not found.\n", name);
        return NULL;
    }
    Prefab *loaded = prefab_find_by_file(path);
    if (loaded) { prefab_add_name(name, loaded); return loaded; }

    Prefab *p = prefab_load_file(path, name);
    if (!p) return NULL;
    printf("Loaded prefab '%s' from '%s': %u vertices, %u triangles\n",
           p->name, p->file, (unsigned)p->mesh.num_points, (unsigned)(p->mesh.num_indices / 3u));
    return p;
}
