#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "map/list.h"
#include "model/emf.h"
#include "model/prefab.h"
#include "render/prim.h"
#include "render/texpool.h"

typedef struct {
    char name[EMF_NAME_MAX];
    Prefab *prefab;
} PrefabName;

static Prefab **g_prefabs;
static size_t g_prefab_count, g_prefab_capacity;
static PrefabName *g_names;
static size_t g_name_count, g_name_capacity;
static TexPool g_textures;
static int g_ready;

static int same_name(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a++) != tolower((unsigned char)*b++)) return 0;
    }
    return *a == '\0' && *b == '\0';
}

static int copy_text(char *out, size_t size, const char *text) {
    const int n = snprintf(out, size, "%s", text ? text : "");
    return n >= 0 && (size_t)n < size;
}

static void add_name(const char *name, Prefab *prefab) {
    if (!name || name[0] == '\0' || prefab_find(name)) return;
    if (g_name_count >= g_name_capacity) {
        const size_t cap = g_name_capacity ? g_name_capacity * 2 : 8;
        PrefabName *grown = realloc(g_names, cap * sizeof(PrefabName));
        if (!grown) return;
        g_names = grown; g_name_capacity = cap;
    }
    copy_text(g_names[g_name_count].name, sizeof g_names[0].name, name);
    g_names[g_name_count++].prefab = prefab;
}

static void add_prefab(Prefab *prefab) {
    if (g_prefab_count >= g_prefab_capacity) {
        const size_t cap = g_prefab_capacity ? g_prefab_capacity * 2 : 8;
        Prefab **grown = realloc(g_prefabs, cap * sizeof(Prefab *));
        if (!grown) return;
        g_prefabs = grown; g_prefab_capacity = cap;
    }
    g_prefabs[g_prefab_count++] = prefab;
    add_name(prefab->name, prefab);
}

const Prefab *prefab_find(const char *name) {
    if (!name) return NULL;
    for (size_t i = 0; i < g_name_count; i++)
        if (same_name(g_names[i].name, name)) return g_names[i].prefab;
    return NULL;
}

int prefab_count(void) { return (int)g_prefab_count; }
const Prefab *prefab_builtin_cube(void) { return prefab_find(PREFAB_BUILTIN_CUBE); }

void prefab_init(void) {
    if (g_ready) return;
    g_ready = 1;
    texpool_init(&g_textures);

    Prefab *cube = calloc(1, sizeof(Prefab));
    if (!cube) return;
    copy_text(cube->name, sizeof cube->name, PREFAB_BUILTIN_CUBE);
    cube->builtin_cube = 1;
    cube->max_x = cube->max_y = cube->max_z = 1.0f;
    add_prefab(cube);
}

void prefab_shutdown(void) {
    for (size_t i = 0; i < g_prefab_count; i++) {
        if (g_prefabs[i] && !g_prefabs[i]->builtin_cube) emf_free(&g_prefabs[i]->mesh);
        free(g_prefabs[i]);
    }
    free(g_prefabs); g_prefabs = NULL; g_prefab_count = g_prefab_capacity = 0;
    free(g_names);   g_names = NULL;   g_name_count = g_name_capacity = 0;
    texpool_free(&g_textures);
    g_ready = 0;
}

static int file_readable(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static int path_is_absolute(const char *path) {
    if (path[0] == '/' || path[0] == '\\') return 1;
    return isalpha((unsigned char)path[0]) && path[1] == ':';
}

static int probe(const char *dir, const char *rel, char *out, size_t size) {
    char path[PREFAB_PATH_MAX];
    int written;
    if (dir && dir[0] != '\0') {
        const size_t len = strlen(dir);
        const char *sep = (dir[len - 1] == '/' || dir[len - 1] == '\\') ? "" : "/";
        written = snprintf(path, sizeof path, "%s%s%s", dir, sep, rel);
    } else {
        written = snprintf(path, sizeof path, "%s", rel);
    }
    if (written < 0 || (size_t)written >= sizeof path || !file_readable(path)) return 0;
    copy_text(out, size, path);
    return 1;
}

static int find_prefab_file(const char *name, const char *base_dir, char *out, size_t size) {
    if (!name || name[0] == '\0') return 0;
    if (path_is_absolute(name)) return probe("", name, out, size);

    const size_t nlen = strlen(name);
    if (strchr(name, '/') || strchr(name, '\\') || (nlen > 4 && same_name(name + nlen - 4, ".emf"))) {
        return probe(base_dir, name, out, size) || probe("", name, out, size);
    }

    static const char *const subdirs[] = { "", "models", "assets/models" };
    const char *game_dir = map_list_game_dir();
    char file[PREFAB_PATH_MAX];
    for (size_t i = 0; i < sizeof subdirs / sizeof subdirs[0]; i++) {
        const int w = subdirs[i][0]
            ? snprintf(file, sizeof file, "%s/%s.emf", subdirs[i], name)
            : snprintf(file, sizeof file, "%s.emf", name);
        if (w < 0 || (size_t)w >= sizeof file) continue;
        if (probe(base_dir, file, out, size) || probe("", file, out, size) || probe(game_dir, file, out, size))
            return 1;
    }
    return 0;
}

static void directory_of(const char *path, char *out, size_t size) {
    out[0] = '\0';
    const char *s = strrchr(path, '/'), *b = strrchr(path, '\\');
    if (!s || (b && b > s)) s = b;
    if (!s) return;
    size_t len = (size_t)(s - path) + 1;
    if (len >= size) len = size - 1;
    memcpy(out, path, len);
    out[len] = '\0';
}

static void base_name(const char *path, char *out, size_t size) {
    const char *s = strrchr(path, '/'), *b = strrchr(path, '\\');
    if (!s || (b && b > s)) s = b;
    copy_text(out, size, s ? s + 1 : path);
    char *dot = strrchr(out, '.');
    if (dot && dot != out) *dot = '\0';
}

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
    directory_of(model_path, dir, sizeof dir);

    if (path_is_absolute(tex_name))
        return probe("", tex_name, path, sizeof path) ? texpool_get(&g_textures, path) : NULL;

    if (!probe(dir, tex_name, path, sizeof path) &&
        !probe(map_list_game_dir(), tex_name, path, sizeof path) &&
        !probe("", tex_name, path, sizeof path)) {
        fprintf(stderr, "Warning: model '%s': cannot find texture '%s'\n", model_path, tex_name);
        return NULL;
    }
    const Texture *tex = texpool_get(&g_textures, path);
    if (!tex) fprintf(stderr, "Warning: model '%s': cannot load texture '%s'\n", model_path, path);
    return tex;
}

static Prefab *load_prefab_file(const char *path, const char *requested) {
    EmfMesh mesh;
    if (!emf_load(path, &mesh)) return NULL;
    Prefab *p = calloc(1, sizeof(Prefab));
    if (!p) { emf_free(&mesh); return NULL; }

    if (mesh.name[0]) copy_text(p->name, sizeof p->name, mesh.name);
    else if (requested && requested[0]) copy_text(p->name, sizeof p->name, requested);
    else {
        base_name(path, p->name, sizeof p->name);
        if (!p->name[0]) copy_text(p->name, sizeof p->name, PREFAB_BUILTIN_CUBE);
    }

    p->mesh = mesh;
    copy_text(p->file, sizeof p->file, path);
    mesh_bounds(&p->mesh, p);
    p->texture = load_prefab_texture(path, p->mesh.texture);
    add_prefab(p);
    if (requested && requested[0] && !same_name(requested, p->name)) add_name(requested, p);
    return p;
}

const Prefab *prefab_get(const char *name, const char *base_dir) {
    if (!name || name[0] == '\0') return NULL;
    prefab_init();
    const Prefab *known = prefab_find(name);
    if (known) return known;

    char path[PREFAB_PATH_MAX];
    if (!find_prefab_file(name, base_dir, path, sizeof path)) {
        fprintf(stderr, "Warning: prefab '%s' not found.\n", name);
        return NULL;
    }
    for (size_t i = 0; i < g_prefab_count; i++) {
        if (g_prefabs[i]->file[0] && strcmp(g_prefabs[i]->file, path) == 0) {
            add_name(name, g_prefabs[i]);
            return g_prefabs[i];
        }
    }

    Prefab *p = load_prefab_file(path, name);
    if (!p) return NULL;
    printf("Loaded prefab '%s' from '%s': %u vertices, %u triangles\n",
           p->name, p->file, (unsigned)p->mesh.num_points, (unsigned)(p->mesh.num_indices / 3u));
    return p;
}
