#ifndef MENU_HUD_H
#define MENU_HUD_H

/* Счётчик FPS и поиск ресурсов запуска (шрифт, servers.txt). */

#include <stddef.h>

#include "render/ui.h"

typedef struct {
    double sample_start;
    unsigned int frames;
    int value;
} FpsCounter;

void fps_init(FpsCounter *counter, double now);
void fps_update(FpsCounter *counter, double now);
void fps_draw(const Ui *ui, const FpsCounter *counter);

const char *app_find_font(char *out, size_t out_size);
void app_server_list_path(char *out, size_t out_size);

#endif /* MENU_HUD_H */
