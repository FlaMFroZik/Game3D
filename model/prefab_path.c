#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "map/list.h"
#include "model/prefab_internal.h"

static int file_readable(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

int prefab_path_is_absolute(const char *path) {
    if (path[0] == '/' || path[0] == '\\') return 1;
    if (isalpha((unsigned char)path[0]) && path[1] == ':') return 1;
    return 0;
}

static int has_separator(const char *name) {
    return strchr(name, '/') != NULL || strchr(name, '\\') != NULL;
}

static int has_emf_extension(const char *name) {
    const size_t len = strlen(name);
    return len > 4 && prefab_same_name(name + len - 4, ".emf");
}

int prefab_probe_file(const char *dir, const char *rel, char *out, size_t size) {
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
    prefab_copy_text(out, size, path);
    return 1;
}

int prefab_find_file(const char *name, const char *base_dir,
                     char *out, size_t size) {
    if (!name || name[0] == '\0') return 0;
    if (prefab_path_is_absolute(name)) return prefab_probe_file("", name, out, size);
    if (has_separator(name) || has_emf_extension(name)) {
        return prefab_probe_file(base_dir, name, out, size)
            || prefab_probe_file("", name, out, size);
    }

    static const char *const subdirs[] = { "", "models", "assets/models" };
    const char *game_dir = map_list_game_dir();
    char file[PREFAB_PATH_MAX];

    for (size_t i = 0; i < sizeof subdirs / sizeof subdirs[0]; i++) {
        const int written = subdirs[i][0]
            ? snprintf(file, sizeof file, "%s/%s.emf", subdirs[i], name)
            : snprintf(file, sizeof file, "%s.emf", name);
        if (written < 0 || (size_t)written >= sizeof file) continue;

        if (prefab_probe_file(base_dir, file, out, size) ||
            prefab_probe_file("", file, out, size) ||
            prefab_probe_file(game_dir, file, out, size)) {
            return 1;
        }
    }
    return 0;
}

void prefab_directory_of(const char *path, char *out, size_t size) {
    out[0] = '\0';
    const char *slash = strrchr(path, '/');
    const char *backslash = strrchr(path, '\\');
    if (!slash || (backslash && backslash > slash)) slash = backslash;
    if (!slash) return;

    size_t len = (size_t)(slash - path) + 1;
    if (len >= size) len = size - 1;
    memcpy(out, path, len);
    out[len] = '\0';
}

void prefab_base_name(const char *path, char *out, size_t size) {
    const char *slash = strrchr(path, '/');
    const char *backslash = strrchr(path, '\\');
    if (!slash || (backslash && backslash > slash)) slash = backslash;
    prefab_copy_text(out, size, slash ? slash + 1 : path);
    char *dot = strrchr(out, '.');
    if (dot && dot != out) *dot = '\0';
}
