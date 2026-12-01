#include "menu/screens.h"

static float smaller(float a, float b) {
    return (a < b) ? a : b;
}

static int clamp_scroll(int scroll, int total, int visible) {
    if (scroll < 0) scroll = 0;
    if (scroll > total - visible) scroll = total - visible;
    if (scroll < 0) scroll = 0;
    return scroll;
}

Screen menu_draw_map_list(Ui *ui, MapMenu *menu, char *out, size_t out_size) {
    const float s = ui->scale;
    const float pad = MENU_PANEL_PAD * s;
    const float panel_h = smaller(MAP_PANEL_MAX_H * s,
                                  (float)ui->height - MAP_PANEL_MARGIN * s);
    const UiRect panel = ui_centered(ui, MAP_PANEL_W * s, panel_h);

    ui_fill(panel, UI_COLOR_PANEL);
    ui_border(panel, MENU_EDGE(s), UI_COLOR_PANEL_EDGE);
    ui_label(ui, panel.x + pad, panel.y + pad, MENU_HEAD_SCALE,
             UI_COLOR_TEXT, "ВЫБОР КАРТЫ");

    const float close_size = MAP_CLOSE_SIZE * s;
    const UiRect close = ui_rect(panel.x + panel.w - pad - close_size,
                                 panel.y + pad, close_size, close_size);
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
