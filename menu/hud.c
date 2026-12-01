#include <stdio.h>

#include "map/list.h"
#include "menu/hud.h"
#include "menu/screens.h"

#define FPS_UPDATE_INTERVAL 0.5
#define FPS_PANEL_MARGIN    10.0f
#define FPS_PANEL_PAD_X      8.0f
#define FPS_PANEL_PAD_Y      4.0f
#define FPS_TEXT_SCALE       0.85f

#define FONT_DIR         "assets/fonts"
#define FONT_FILE        "DejaVuSans.ttf"
#define SERVER_LIST_FILE "servers.txt"

void fps_init(FpsCounter *counter, double now) {
    counter->sample_start = now;
    counter->frames = 0;
    counter->value = 0;
}

void fps_update(FpsCounter *counter, double now) {
    counter->frames++;
    const double elapsed = now - counter->sample_start;
    if (elapsed >= FPS_UPDATE_INTERVAL) {
        counter->value = (int)((double)counter->frames / elapsed + 0.5);
        counter->sample_start = now;
        counter->frames = 0;
    }
}

void fps_draw(const Ui *ui, const FpsCounter *counter) {
    char text[32];
    snprintf(text, sizeof text, "FPS: %d", counter->value);

    const float s = ui->scale;
    const float pad_x = FPS_PANEL_PAD_X * s, pad_y = FPS_PANEL_PAD_Y * s;
    const float panel_w = ui_text_width(ui, text, FPS_TEXT_SCALE) + 2.0f * pad_x;
    const float panel_h = ui_text_height(ui, FPS_TEXT_SCALE) + 2.0f * pad_y;
    const float margin = FPS_PANEL_MARGIN * s;
    const UiRect panel = ui_rect((float)ui->width - margin - panel_w, margin, panel_w, panel_h);

    ui_fill(panel, UI_COLOR_PANEL);
    ui_border(panel, MENU_EDGE(s), UI_COLOR_PANEL_EDGE);
    ui_label(ui, panel.x + pad_x, panel.y + pad_y, FPS_TEXT_SCALE, UI_COLOR_TEXT, text);
}

static int file_exists(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    fclose(file);
    return 1;
}

const char *app_find_font(char *out, size_t out_size) {
    const char *roots[2] = { map_list_game_dir(), "." };
    for (int i = 0; i < 2; i++) {
        snprintf(out, out_size, "%s/%s/%s", roots[i], FONT_DIR, FONT_FILE);
        if (file_exists(out)) return out;
        snprintf(out, out_size, "%s/%s", roots[i], FONT_FILE);
        if (file_exists(out)) return out;
    }
    out[0] = '\0';
    return NULL;
}

void app_server_list_path(char *out, size_t out_size) {
    snprintf(out, out_size, "%s/%s", map_list_game_dir(), SERVER_LIST_FILE);
    if (file_exists(out)) return;
    snprintf(out, out_size, "%s", SERVER_LIST_FILE);
}
