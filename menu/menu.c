#include <stdio.h>

#include "map/list.h"
#include "menu/screens.h"
#include "physics/physics.h"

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
    char text[96];
    const int tps = (int)(client_tps() + 0.5);
    const double ping = client_ping_ms();
    if (ping > 0.0) {
        snprintf(text, sizeof text, "FPS: %d | TPS: %d | PING: %d ms",
                 counter->value, tps, (int)(ping + 0.5));
    } else {
        snprintf(text, sizeof text, "FPS: %d | TPS: %d | PING: -",
                 counter->value, tps);
    }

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

void menu_frame_begin(Ui *ui, const WinWindow *window, const Font *font) {
    int width, height;
    win_size(window, &width, &height);

    ui_frame_begin(ui, font, width, height);
    win_pointer_pixels(window, &ui->pointer_x, &ui->pointer_y);
    ui->clicked = win_mouse_clicked(0);
    ui->wheel = (float)win_scroll_delta();
}

Screen menu_draw_main(Ui *ui) {
    const float s = ui->scale;
    const UiRect panel = ui_centered(ui, MENU_PANEL_W * s, MENU_MAIN_PANEL_H * s);

    ui_fill(panel, UI_COLOR_PANEL);
    ui_border(panel, MENU_EDGE(s), UI_COLOR_PANEL_EDGE);
    ui_label_in(ui, ui_rect(panel.x, panel.y + MENU_PANEL_PAD * s, panel.w, 40.0f * s),
                MENU_TITLE_SCALE, UI_COLOR_TEXT, "GAME3D");

    const float bw = panel.w - 2.0f * MENU_PANEL_PAD * s;
    const float bx = panel.x + MENU_PANEL_PAD * s;
    float y = panel.y + 86.0f * s;

    if (ui_button(ui, ui_rect(bx, y, bw, MENU_BUTTON_H * s),
                  "Однопользовательская игра", UI_BUTTON_DEFAULT)) return SCREEN_MAP_LIST;
    y += (MENU_BUTTON_H + MENU_BUTTON_GAP) * s;
    if (ui_button(ui, ui_rect(bx, y, bw, MENU_BUTTON_H * s),
                  "Многопользовательская игра", UI_BUTTON_DEFAULT)) return SCREEN_MULTIPLAYER;
    y += (MENU_BUTTON_H + MENU_BUTTON_GAP) * s;
    if (ui_button(ui, ui_rect(bx, y, bw, MENU_BUTTON_H * s),
                  "ВЫЙТИ", UI_BUTTON_DANGER)) return SCREEN_QUIT;

    return SCREEN_MAIN_MENU;
}

Screen menu_draw_pause(Ui *ui) {
    const float s = ui->scale;
    const UiRect panel = ui_centered(ui, MENU_PANEL_W * s, MENU_PAUSE_PANEL_H * s);

    ui_fill(panel, UI_COLOR_PANEL);
    ui_border(panel, MENU_EDGE(s), UI_COLOR_PANEL_EDGE);
    ui_label_in(ui, ui_rect(panel.x, panel.y + MENU_PANEL_PAD * s, panel.w, 32.0f * s),
                MENU_HEAD_SCALE, UI_COLOR_TEXT, "ПАУЗА");

    const float bw = panel.w - 2.0f * MENU_PANEL_PAD * s;
    const float bx = panel.x + MENU_PANEL_PAD * s;
    const float top_y = panel.y + 90.0f * s;
    const float bottom_y = panel.y + panel.h - MENU_PANEL_PAD * s - MENU_BUTTON_H * s;

    if (ui_button(ui, ui_rect(bx, top_y, bw, MENU_BUTTON_H * s),
                  "ЗАКРЫТЬ МЕНЮ", UI_BUTTON_DEFAULT)) return SCREEN_PLAYING;
    if (ui_button(ui, ui_rect(bx, bottom_y, bw, MENU_BUTTON_H * s),
                  "ВЫЙТИ", UI_BUTTON_DANGER)) return SCREEN_MAIN_MENU;

    return SCREEN_PAUSE;
}

static float smaller(float a, float b) { return (a < b) ? a : b; }

static int clamp_scroll(int scroll, int total, int visible) {
    if (scroll < 0) scroll = 0;
    if (scroll > total - visible) scroll = total - visible;
    if (scroll < 0) scroll = 0;
    return scroll;
}

Screen menu_draw_map_list(Ui *ui, MapMenu *menu, char *out, size_t out_size) {
    const float s = ui->scale, pad = MENU_PANEL_PAD * s;
    const float panel_h = smaller(MAP_PANEL_MAX_H * s, (float)ui->height - MAP_PANEL_MARGIN * s);
    const UiRect panel = ui_centered(ui, MAP_PANEL_W * s, panel_h);

    ui_fill(panel, UI_COLOR_PANEL);
    ui_border(panel, MENU_EDGE(s), UI_COLOR_PANEL_EDGE);
    ui_label(ui, panel.x + pad, panel.y + pad, MENU_HEAD_SCALE, UI_COLOR_TEXT, "ВЫБОР КАРТЫ");

    const float close_size = MAP_CLOSE_SIZE * s;
    const UiRect close = ui_rect(panel.x + panel.w - pad - close_size, panel.y + pad, close_size, close_size);
    if (ui_button(ui, close, "X", UI_BUTTON_DEFAULT)) return SCREEN_MAIN_MENU;

    const int rows = menu->maps.count + 1;
    const float row_h = MAP_ROW_H * s;
    const float list_top = panel.y + MAP_HEAD_H * s;
    const float list_bottom = panel.y + panel_h - pad;

    int visible = (int)((list_bottom - list_top) / row_h);
    if (visible < 1) visible = 1;
    if (visible > rows) visible = rows;

    menu->scroll = clamp_scroll(menu->scroll, rows, visible);
    menu->scroll = clamp_scroll(menu->scroll - (int)ui->wheel, rows, visible);

    for (int i = 0; i < visible; i++) {
        const int row = menu->scroll + i;
        const UiRect item = ui_rect(panel.x + pad, list_top + (float)i * row_h,
                                    panel.w - 2.0f * pad, row_h - 4.0f * s);
        const char *label = (row == 0) ? "БЕЗ КАРТЫ" : menu->maps.names[row - 1];
        if (ui_button(ui, item, label, UI_BUTTON_DEFAULT)) {
            if (row == 0) out[0] = '\0';
            else map_list_path(&menu->maps, row - 1, out, out_size);
            return SCREEN_PLAYING;
        }
    }

    if (menu->maps.count == 0) {
        ui_label(ui, panel.x + pad, list_top + row_h + 8.0f * s, 0.9f,
                 UI_COLOR_TEXT_DIM, "РЯДОМ С ИГРОЙ НЕТ ФАЙЛОВ .TFM");
    } else if (rows > visible) {
        ui_label(ui, panel.x + pad, list_bottom + 2.0f * s, 0.8f,
                 UI_COLOR_TEXT_DIM, MAP_LIST_SCROLL_HINT);
    }
    return SCREEN_MAP_LIST;
}
