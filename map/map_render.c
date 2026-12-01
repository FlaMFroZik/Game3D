#include <GL/gl.h>

#include "map/map_internal.h"

static void draw_model(const MapObject *object, const Prefab *prefab) {
    const EmfMesh *mesh = &prefab->mesh;
    if (!mesh->points || !mesh->indices || mesh->num_indices == 0) return;

    const MapBounds b = map_object_bounds(object);
    const float len_x = b.max_x - b.min_x;
    const float len_y = b.max_y - b.min_y;
    const float len_z = b.max_z - b.min_z;
    if (len_x <= 0.0f || len_y <= 0.0f || len_z <= 0.0f) return;

    const float base_x = (prefab->max_x - prefab->min_x > 0.0f)
                       ? (prefab->max_x - prefab->min_x) : 1.0f;
    const float base_y = (prefab->max_y - prefab->min_y > 0.0f)
                       ? (prefab->max_y - prefab->min_y) : 1.0f;
    const float base_z = (prefab->max_z - prefab->min_z > 0.0f)
                       ? (prefab->max_z - prefab->min_z) : 1.0f;

    const float scale_x = len_x / base_x;
    const float scale_y = len_y / base_y;
    const float scale_z = len_z / base_z;

    glBegin(GL_TRIANGLES);
    for (uint32_t i = 0; i < mesh->num_indices; i++) {
        const uint32_t v = mesh->indices[i];
        const float u = mesh->uvs ? mesh->uvs[v * 2 + 0] : 0.0f;
        const float w = mesh->uvs ? mesh->uvs[v * 2 + 1] : 0.0f;

        glTexCoord2f(u, w);
        glVertex3f(b.min_x + (mesh->points[v * 3 + 0] - prefab->min_x) * scale_x,
                   b.min_y + (mesh->points[v * 3 + 1] - prefab->min_y) * scale_y,
                   b.min_z + (mesh->points[v * 3 + 2] - prefab->min_z) * scale_z);
    }
    glEnd();
}

void map_render(const Texture *fallback) {
    GLuint bound = 0;

    for (size_t i = 0; i < g_map.count; i++) {
        const MapObject *object = &g_map.objects[i];
        const Prefab *prefab = object->prefab;
        const int is_cube = !prefab || prefab->builtin_cube;

        const Texture *tex = object->texture;
        if (!tex && prefab) tex = prefab->texture;
        if (!tex) tex = fallback;
        if (!tex) continue;

        if (tex->id != bound) {
            glBindTexture(GL_TEXTURE_2D, tex->id);
            bound = tex->id;
        }

        if (is_cube) {
            map_draw_cube(object, tex);
        } else {
            draw_model(object, prefab);
        }
    }
}
