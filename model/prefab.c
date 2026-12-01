#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "model/prefab_internal.h"

typedef struct {
    char name[EMF_NAME_MAX];
    Prefab *prefab;
} PrefabName;

static Prefab **g_prefabs;
static size_t g_prefab_count, g_prefab_capacity;
static PrefabName *g_names;
static size_t g_name_count, g_name_capacity;
TexPool g_prefab_textures;
static int g_ready;

int prefab_same_name(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a++) != tolower((unsigned char)*b++)) return 0;
    }
    return *a == '\0' && *b == '\0';
}

int prefab_copy_text(char *out, size_t size, const char *text) {
    const int n = snprintf(out, size, "%s", text ? text : "");
    return n >= 0 && (size_t)n < size;
}

void prefab_add_name(const char *name, Prefab *prefab) {
    if (!name || name[0] == '\0' || prefab_find(name)) return;
    if (g_name_count >= g_name_capacity) {
        const size_t cap = g_name_capacity ? g_name_capacity * 2 : 8;
        PrefabName *grown = realloc(g_names, cap * sizeof(PrefabName));
        if (!grown) return;
        g_names = grown; g_name_capacity = cap;
    }
    prefab_copy_text(g_names[g_name_count].name, sizeof g_names[0].name, name);
    g_names[g_name_count++].prefab = prefab;
}

void prefab_add_entry(Prefab *prefab) {
    if (g_prefab_count >= g_prefab_capacity) {
        const size_t cap = g_prefab_capacity ? g_prefab_capacity * 2 : 8;
        Prefab **grown = realloc(g_prefabs, cap * sizeof(Prefab *));
        if (!grown) return;
        g_prefabs = grown; g_prefab_capacity = cap;
    }
    g_prefabs[g_prefab_count++] = prefab;
    prefab_add_name(prefab->name, prefab);
}

Prefab *prefab_find_by_file(const char *path) {
    for (size_t i = 0; i < g_prefab_count; i++)
        if (g_prefabs[i]->file[0] && strcmp(g_prefabs[i]->file, path) == 0) return g_prefabs[i];
    return NULL;
}

const Prefab *prefab_find(const char *name) {
    if (!name) return NULL;
    for (size_t i = 0; i < g_name_count; i++)
        if (prefab_same_name(g_names[i].name, name)) return g_names[i].prefab;
    return NULL;
}

int prefab_count(void) { return (int)g_prefab_count; }
const Prefab *prefab_builtin_cube(void) { return prefab_find(PREFAB_BUILTIN_CUBE); }

void prefab_init(void) {
    if (g_ready) return;
    g_ready = 1;
    texpool_init(&g_prefab_textures);
    Prefab *cube = calloc(1, sizeof(Prefab));
    if (!cube) return;
    prefab_copy_text(cube->name, sizeof cube->name, PREFAB_BUILTIN_CUBE);
    cube->builtin_cube = 1;
    cube->max_x = cube->max_y = cube->max_z = 1.0f;
    prefab_add_entry(cube);
}

void prefab_shutdown(void) {
    for (size_t i = 0; i < g_prefab_count; i++) {
        if (g_prefabs[i] && !g_prefabs[i]->builtin_cube) emf_free(&g_prefabs[i]->mesh);
        free(g_prefabs[i]);
    }
    free(g_prefabs); g_prefabs = NULL; g_prefab_count = g_prefab_capacity = 0;
    free(g_names);   g_names = NULL;   g_name_count = g_name_capacity = 0;
    texpool_free(&g_prefab_textures);
    g_ready = 0;
}
