#include "menu/screens.h"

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

    ui_label_in(ui,
                ui_rect(panel.x, panel.y + MENU_PANEL_PAD * s, panel.w, 40.0f * s),
                MENU_TITLE_SCALE, UI_COLOR_TEXT, "GAME3D");

    const float button_w = panel.w - 2.0f * MENU_PANEL_PAD * s;
    const float button_x = panel.x + MENU_PANEL_PAD * s;
    float y = panel.y + 86.0f * s;

    if (ui_button(ui, ui_rect(button_x, y, button_w, MENU_BUTTON_H * s),
                  "Однопользовательская игра", UI_BUTTON_DEFAULT)) {
        return SCREEN_MAP_LIST;
    }

    y += (MENU_BUTTON_H + MENU_BUTTON_GAP) * s;
    if (ui_button(ui, ui_rect(button_x, y, button_w, MENU_BUTTON_H * s),
                  "Многопользовательская игра", UI_BUTTON_DEFAULT)) {
        return SCREEN_MULTIPLAYER;
    }

    y += (MENU_BUTTON_H + MENU_BUTTON_GAP) * s;
    if (ui_button(ui, ui_rect(button_x, y, button_w, MENU_BUTTON_H * s),
                  "ВЫЙТИ", UI_BUTTON_DANGER)) {
        return SCREEN_QUIT;
    }

    return SCREEN_MAIN_MENU;
}

Screen menu_draw_pause(Ui *ui) {
    const float s = ui->scale;
    const UiRect panel = ui_centered(ui, MENU_PANEL_W * s, MENU_PAUSE_PANEL_H * s);

    ui_fill(panel, UI_COLOR_PANEL);
    ui_border(panel, MENU_EDGE(s), UI_COLOR_PANEL_EDGE);

    ui_label_in(ui,
                ui_rect(panel.x, panel.y + MENU_PANEL_PAD * s, panel.w, 32.0f * s),
                MENU_HEAD_SCALE, UI_COLOR_TEXT, "ПАУЗА");

    const float button_w = panel.w - 2.0f * MENU_PANEL_PAD * s;
    const float button_x = panel.x + MENU_PANEL_PAD * s;
    const float top_y = panel.y + 90.0f * s;
    const float bottom_y = panel.y + panel.h - MENU_PANEL_PAD * s - MENU_BUTTON_H * s;

    if (ui_button(ui, ui_rect(button_x, top_y, button_w, MENU_BUTTON_H * s),
                  "ЗАКРЫТЬ МЕНЮ", UI_BUTTON_DEFAULT)) {
        return SCREEN_PLAYING;
    }
    if (ui_button(ui, ui_rect(button_x, bottom_y, button_w, MENU_BUTTON_H * s),
                  "ВЫЙТИ", UI_BUTTON_DANGER)) {
        return SCREEN_MAIN_MENU;
    }

    return SCREEN_PAUSE;
}
