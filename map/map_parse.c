#include <stdio.h>

#include "map/map_internal.h"

#define MAP_LINE_MAX   512
#define MAP_MAX_TOKENS 16
#define MAP_TOKEN_MAX  256

static int add_parsed_object(const Prefab *prefab, char *tokens[], int numbers,
                             int count, int line_num, const MapDefaults *def) {
    if (numbers + 6 > count) {
        fprintf(stderr, "Warning: line %d: expected 'x y z sx sy sz', only %d values given\n",
                line_num, count - numbers);
        return 1;
    }

    float v[6];
    for (int i = 0; i < 6; i++) {
        if (!map_token_is_number(tokens[numbers + i], &v[i])) {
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
    map_apply_options(&obj, tokens, numbers + 6, count, line_num);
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

    map_remember_dir(filename);
    MapDefaults def = {NULL, 0.0f, MAP_UV_TILE};
    char line[MAP_LINE_MAX];
    int line_num = 0, legacy_warned = 0;

    while (fgets(line, sizeof(line), f)) {
        char storage[MAP_MAX_TOKENS * MAP_TOKEN_MAX];
        char *tokens[MAP_MAX_TOKENS];
        int overflow = 0;
        const int count = map_tokenize(line, storage, sizeof(storage), tokens, MAP_MAX_TOKENS, &overflow);
        line_num++;
        if (overflow) fprintf(stderr, "Warning: line %d: too many tokens or too long a line\n", line_num);
        if (count == 0) continue;
        if (map_is_directive(tokens[0])) { map_apply_directive(tokens, count, line_num, &def); continue; }

        float legacy;
        int ok = 1;
        if (map_token_is_number(tokens[0], &legacy)) {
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
