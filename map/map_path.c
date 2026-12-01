#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "map/map_internal.h"

static int path_is_absolute(const char *path) {
    if (path[0] == '/' || path[0] == '\\') return 1;
    if (isalpha((unsigned char)path[0]) && path[1] == ':') return 1;
    return 0;
}

static int file_readable(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static int join_path(char *out, size_t out_size, const char *dir, const char *name) {
    const int written = snprintf(out, out_size, "%s%s", dir, name);
    return written > 0 && (size_t)written < out_size;
}

void map_remember_dir(const char *filename) {
    g_map_base_dir[0] = '\0';

    const char *slash = strrchr(filename, '/');
    const char *backslash = strrchr(filename, '\\');
    if (!slash || (backslash && backslash > slash)) slash = backslash;
    if (!slash) return;

    size_t len = (size_t)(slash - filename) + 1;
    if (len >= sizeof(g_map_base_dir)) len = sizeof(g_map_base_dir) - 1;
    memcpy(g_map_base_dir, filename, len);
    g_map_base_dir[len] = '\0';
}

static int resolve_texture_path(const char *name, char *out, size_t out_size) {
    if (name[0] == '\0') return 0;
    if (path_is_absolute(name)) return join_path(out, out_size, "", name);

    if (g_map_base_dir[0] != '\0' &&
        join_path(out, out_size, g_map_base_dir, name) && file_readable(out)) {
        return 1;
    }
    if (file_readable(name)) return join_path(out, out_size, "", name);

    if (g_map_base_dir[0] != '\0' &&
        join_path(out, out_size, g_map_base_dir, name)) {
        return 1;
    }
    return join_path(out, out_size, "", name);
}

const Texture *map_load_texture(const char *name, int line_num) {
    char path[TEXPOOL_PATH_MAX];

    if (!resolve_texture_path(name, path, sizeof(path))) {
        fprintf(stderr, "Warning: line %d: empty texture name\n", line_num);
        return NULL;
    }

    const Texture *tex = texpool_get(&g_map.textures, path);
    if (!tex) {
        fprintf(stderr,
                "Warning: line %d: cannot load texture '%s', using the default texture\n",
                line_num, path);
    }
    return tex;
}
