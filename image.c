#include <stdio.h>
#include <stdlib.h>

#include "image.h"
#include "image/pixel.h"

int image_load(const char *filename, Image *img) {
    img->data = NULL;

    FILE *f = fopen(filename, "rb");
    if (!f) return 0;

    int ok = fread(&img->x, sizeof(img->x), 1, f) == 1
          && fread(&img->y, sizeof(img->y), 1, f) == 1
          && fread(&img->format, sizeof(img->format), 1, f) == 1
          && img->x > 0 && img->y > 0;

    const size_t n = ok ? (size_t)img->x * (size_t)img->y : 0;
    const size_t size = ok ? image_data_size(img->format, n) : 0;
    ok = ok && size > 0;

    if (ok) {
        img->data = malloc(size);
        ok = img->data && fread(img->data, 1, size, f) == size;
    }
    fclose(f);

    if (!ok) image_free(img);
    return ok;
}

void image_free(Image *img) {
    free(img->data);
    img->data = NULL;
}
