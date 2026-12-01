#include <stdio.h>
#include <string.h>

#include "map/map_internal.h"

static void set_texture(const Texture **texture, const char *name, int line_num) {
    const Texture *tex = map_load_texture(name, line_num);
    if (tex) *texture = tex;
}

int map_is_directive(const char *key) {
    return strcmp(key, "texture") == 0 || strcmp(key, "tex") == 0
        || strcmp(key, "tile") == 0
        || strcmp(key, "repeat") == 0 || strcmp(key, "stretch") == 0;
}

void map_apply_directive(char *tokens[], int count, int line_num, MapDefaults *def) {
    const char *key = tokens[0];
    const char *arg = (count > 1) ? tokens[1] : NULL;

    if (strcmp(key, "texture") == 0 || strcmp(key, "tex") == 0) {
        if (!arg) {
            fprintf(stderr, "Warning: line %d: 'texture' needs a file name\n", line_num);
            return;
        }
        set_texture(&def->texture, arg, line_num);
    } else if (strcmp(key, "tile") == 0) {
        if (!arg) {
            def->tile = 0.0f;
        } else if (!map_parse_tile(arg, &def->tile)) {
            fprintf(stderr, "Warning: line %d: 'tile' expects a size in meters, got '%s'\n",
                    line_num, arg);
        }
    } else if (strcmp(key, "repeat") == 0) {
        def->uv = MAP_UV_TILE;
    } else if (strcmp(key, "stretch") == 0) {
        def->uv = MAP_UV_STRETCH;
    }
}

void map_apply_options(MapObject *obj, char *tokens[], int start, int count, int line_num) {
    for (int i = start; i < count; i++) {
        const char *tok = tokens[i];
        const char *val;
        if ((val = map_option_value(tok, "tex")) || (val = map_option_value(tok, "texture"))) {
            set_texture(&obj->texture, val, line_num);
        } else if ((val = map_option_value(tok, "tile"))) {
            if (!map_parse_tile(val, &obj->tile)) {
                fprintf(stderr, "Warning: line %d: 'tile=' expects a size in meters, got '%s'\n",
                        line_num, val);
            }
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
