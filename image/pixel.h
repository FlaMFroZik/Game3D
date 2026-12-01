#ifndef IMAGE_PIXEL_H
#define IMAGE_PIXEL_H

/* Распаковка пикселей различных форматов Image. */

#include <stddef.h>
#include <stdint.h>

#include "image.h"

size_t image_data_size(unsigned char format, size_t count);

#endif /* IMAGE_PIXEL_H */
