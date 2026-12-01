#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <GL/gl.h>

#include "image.h"
#include "render/prim.h"

static unsigned char *unpack_pixels(const Image *img, int has_alpha) {
    const int n = img->x * img->y;
    const int channels = has_alpha ? 4 : 3;

    unsigned char *pixels = malloc((size_t)n * (size_t)channels);
    if (!pixels) return NULL;

    for (int i = 0; i < n; i++) {
        uint8_t rgba[4];
        image_get_pixel(img, i, &rgba[0], &rgba[1], &rgba[2], &rgba[3]);
        memcpy(&pixels[(size_t)i * (size_t)channels], rgba, (size_t)channels);
    }
    return pixels;
}

static GLuint upload_texture_2d(int w, int h, int has_alpha, const unsigned char *pixels) {
    const GLint internal = has_alpha ? GL_RGBA : GL_RGB;
    const GLenum format = has_alpha ? GL_RGBA : GL_RGB;
    GLuint id = 0;

    glGenTextures(1, &id);
    if (id == 0) return 0;

    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, internal, w, h, 0, format, GL_UNSIGNED_BYTE, pixels);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    return id;
}

Texture prim_load_texture(const char *filename) {
    Texture tex = {0, 0, 0};
    Image img = {0};

    if (!image_load(filename, &img)) {
        fprintf(stderr, "Error: cannot load texture file '%s'\n", filename);
        return tex;
    }

    const int w = img.x, h = img.y;
    printf("Loaded texture: %dx%d, format %d\n", w, h, img.format);

    const int has_alpha = image_has_alpha(&img);
    unsigned char *pixels = unpack_pixels(&img, has_alpha);
    image_free(&img);
    if (!pixels) return tex;

    tex.id = upload_texture_2d(w, h, has_alpha, pixels);
    free(pixels);
    if (tex.id != 0) { tex.width = w; tex.height = h; }
    return tex;
}

Texture prim_make_default_texture(void) {
    static const unsigned char pixels[12] = {
        78, 126, 66,   92, 146, 75,
        92, 146, 75,   78, 126, 66
    };
    Texture tex = {0, 0, 0};
    tex.id = upload_texture_2d(2, 2, 0, pixels);
    if (tex.id != 0) { tex.width = 2; tex.height = 2; }
    return tex;
}

void prim_free_texture(Texture *tex) {
    if (tex->id != 0) glDeleteTextures(1, &tex->id);
    tex->id = 0;
    tex->width = tex->height = 0;
}
