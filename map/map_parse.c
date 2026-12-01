#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "map/map_internal.h"

#define MAP_LINE_MAX   512
#define MAP_MAX_TOKENS 16
#define MAP_TOKEN_MAX  256

typedef struct {
    const Texture *texture;
    float tile;
    MapUvMode uv;
} MapDefaults;

static int path_is_absolute(const char *path) {
    if (path[0] == '/' || path[0] == '\\') return 1;
    return isalpha((unsigned char)path[0]) && path[1] == ':';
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

static void remember_map_dir(const char *filename) {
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
    if (g_map_base_dir[0] != '\0' && join_path(out, out_size, g_map_base_dir, name)
        && file_readable(out)) return 1;
    if (file_readable(name)) return join_path(out, out_size, "", name);
    if (g_map_base_dir[0] != '\0' && join_path(out, out_size, g_map_base_dir, name)) return 1;
    return join_path(out, out_size, "", name);
}

static const Texture *load_map_texture(const char *name, int line_num) {
    char path[TEXPOOL_PATH_MAX];
    if (!resolve_texture_path(name, path, sizeof(path))) {
        fprintf(stderr, "Warning: line %d: empty texture name\n", line_num);
        return NULL;
    }
    const Texture *tex = texpool_get(&g_map.textures, path);
    if (!tex) fprintf(stderr, "Warning: line %d: cannot load texture '%s'\n", line_num, path);
    return tex;
}

static void set_texture(const Texture **texture, const char *name, int line_num) {
    const Texture *tex = load_map_texture(name, line_num);
    if (tex) *texture = tex;
}

static int tokenize(const char *line, char *storage, size_t storage_size,
                    char *tokens[], int max_tokens, int *overflow) {
    int count = 0;
    size_t used = 0;
    const char *p = line;
    if (overflow) *overflow = 0;

    while (*p != '\0') {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p == '\0' || *p == '#') break;
        if (count == max_tokens || used + 1 >= storage_size) {
            if (overflow) *overflow = 1;
            break;
        }
        tokens[count++] = storage + used;

        char quote = '\0';
        while (*p != '\0') {
            const char c = *p;
            if (quote != '\0') {
                if (c == quote) { quote = '\0'; p++; continue; }
            } else if (c == '"' || c == '\'') {
                quote = c; p++; continue;
            } else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                break;
            }
            if (used + 1 >= storage_size) break;
            storage[used++] = c;
            p++;
        }
        storage[used++] = '\0';
    }
    return count;
}

static int token_is_number(const char *token, float *out) {
    char *end = NULL;
    const float value = strtof(token, &end);
    if (end == token || *end != '\0' || !isfinite(value)) return 0;
    *out = value;
    return 1;
}

static int parse_tile(const char *text, float *out) {
    float meters = 0.0f;
    if (!token_is_number(text, &meters) || meters < 0.0f) return 0;
    *out = meters;
    return 1;
}

static const char *option_value(const char *token, const char *key) {
    const size_t len = strlen(key);
    return (strncmp(token, key, len) == 0 && token[len] == '=') ? token + len + 1 : NULL;
}

static int is_directive(const char *key) {
    return strcmp(key, "texture") == 0 || strcmp(key, "tex") == 0
        || strcmp(key, "tile") == 0
        || strcmp(key, "repeat") == 0 || strcmp(key, "stretch") == 0;
}

static void apply_directive(char *tokens[], int count, int line_num, MapDefaults *def) {
    const char *key = tokens[0];
    const char *arg = (count > 1) ? tokens[1] : NULL;

    if (strcmp(key, "texture") == 0 || strcmp(key, "tex") == 0) {
        if (!arg) fprintf(stderr, "Warning: line %d: 'texture' needs a file name\n", line_num);
        else set_texture(&def->texture, arg, line_num);
    } else if (strcmp(key, "tile") == 0) {
        if (!arg) def->tile = 0.0f;
        else if (!parse_tile(arg, &def->tile))
            fprintf(stderr, "Warning: line %d: 'tile' expects a size in meters, got '%s'\n", line_num, arg);
    } else if (strcmp(key, "repeat") == 0) {
        def->uv = MAP_UV_TILE;
    } else if (strcmp(key, "stretch") == 0) {
        def->uv = MAP_UV_STRETCH;
    }
}

static void apply_options(MapObject *obj, char *tokens[], int start, int count, int line_num) {
    for (int i = start; i < count; i++) {
        const char *tok = tokens[i], *val;
        if ((val = option_value(tok, "tex")) || (val = option_value(tok, "texture"))) {
            set_texture(&obj->texture, val, line_num);
        } else if ((val = option_value(tok, "tile"))) {
            if (!parse_tile(val, &obj->tile))
                fprintf(stderr, "Warning: line %d: 'tile=' expects a size in meters, got '%s'\n", line_num, val);
        } else if (strcmp(tok, "stretch") == 0) {
            obj->uv = MAP_UV_STRETCH;
        } else if (strcmp(tok, "repeat") == 0) {
            obj->uv = MAP_UV_TILE;
        } else if (strchr(tok, '=') == NULL) {
            set_texture(&obj->texture, tok, line_num);
        } else {
            fprintf(stderr, "Warning: line %d: unknown object option '%s'\n", line_num, tok);
        }
    }
}

static int add_parsed_object(const Prefab *prefab, char *tokens[], int numbers,
                             int count, int line_num, const MapDefaults *def) {
    if (numbers + 6 > count) {
        fprintf(stderr, "Warning: line %d: expected 'x y z sx sy sz', only %d values given\n",
                line_num, count - numbers);
        return 1;
    }

    float v[6];
    for (int i = 0; i < 6; i++) {
        if (!token_is_number(tokens[numbers + i], &v[i])) {
            fprintf(stderr, "Warning: line %d: expected 'x y z sx sy sz', got '%s'\n",
                    line_num, tokens[numbers + i]);
            return 1;
        }
    }

    const int is_cube = !prefab || prefab->builtin_cube;
    MapObject obj = {
        v[0], v[1], v[2], v[3], v[4], v[5],
        prefab, is_cube ? def->texture : prefab->texture, def->tile, def->uv
    };
    apply_options(&obj, tokens, numbers + 6, count, line_num);
    return map_add_object(&obj);
}

int map_load(const char *filename) {
    map_init();
    if (!filename) return 0;

    FILE *f = fopen(filename, "r");
    if (!f) {
        fprintf(stderr, "Warning: could not open map file '%s', falling back to procedural generation.\n", filename);
        return 0;
    }

    remember_map_dir(filename);
    MapDefaults def = {NULL, 0.0f, MAP_UV_TILE};
    char line[MAP_LINE_MAX];
    int line_num = 0, legacy_warned = 0;

    while (fgets(line, sizeof(line), f)) {
        char storage[MAP_MAX_TOKENS * MAP_TOKEN_MAX];
        char *tokens[MAP_MAX_TOKENS];
        int overflow = 0;
        const int count = tokenize(line, storage, sizeof(storage), tokens, MAP_MAX_TOKENS, &overflow);
        line_num++;
        if (overflow) fprintf(stderr, "Warning: line %d: too many tokens or too long a line\n", line_num);
        if (count == 0) continue;
        if (is_directive(tokens[0])) { apply_directive(tokens, count, line_num, &def); continue; }

        float legacy;
        int ok = 1;
        if (token_is_number(tokens[0], &legacy)) {
            if (!legacy_warned) {
                fprintf(stderr, "Warning: line %d: legacy object line read as '%s'\n", line_num, PREFAB_BUILTIN_CUBE);
                legacy_warned = 1;
            }
            ok = add_parsed_object(prefab_get(PREFAB_BUILTIN_CUBE, g_map_base_dir), tokens, 0, count, line_num, &def);
        } else if (count < 7) {
            fprintf(stderr, "Warning: line %d: expected '<prefab> x y z sx sy sz'\n", line_num);
        } else {
            const Prefab *prefab = prefab_get(tokens[0], g_map_base_dir);
            if (prefab) ok = add_parsed_object(prefab, tokens, 1, count, line_num, &def);
        }

        if (!ok) { fclose(f); map_free(); return 0; }
    }

    fclose(f);
    printf("Loaded map '%s': %d objects, %d textures, %d prefabs\n",
           filename, (int)g_map.count, (int)texpool_count(&g_map.textures), prefab_count());
    g_map.is_loaded = 1;
    return 1;
}
