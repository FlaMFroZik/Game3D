#include <stdio.h>
#include <string.h>

#include "menu/screens.h"

static int direct_endpoint_char(int cp) {
    return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
           (cp >= '0' && cp <= '9') || cp == '.' || cp == ':' ||
           cp == '-' || cp == '_' || cp == '[' || cp == ']' || cp == '%';
}

static int update_direct_endpoint(ServerMenu *menu) {
    int submit = 0, event;
    while ((event = win_text_event()) != 0) {
        const size_t len = strlen(menu->direct_endpoint);
        if (event == WIN_TEXT_BACKSPACE) {
            if (len > 0) menu->direct_endpoint[len - 1] = '\0';
        } else if (event == WIN_TEXT_ENTER) {
            submit = 1;
        } else if (direct_endpoint_char(event) && len < MULTIPLAYER_ENDPOINT_MAX) {
            menu->direct_endpoint[len] = (char)event;
            menu->direct_endpoint[len + 1] = '\0';
        }
    }
    return submit;
}

static const char *direct_endpoint_visible(const Ui *ui, const char *endpoint,
                                           float max_w, char *out, size_t out_size) {
    const char *start = endpoint;
    if (endpoint[0] == '\0') return "IP:PORT";
    while (start[0] != '\0') {
        snprintf(out, out_size, "%s|", start);
        if (ui_text_width(ui, out, 1.0f) <= max_w) return out;
        start++;
    }
    snprintf(out, out_size, "|");
    return out;
}

void menu_draw_direct_modal(Ui *ui, MultiplayerClient *client,
                            MultiplayerServerBrowser *browser,
                            ServerMenu *menu, int modal_was_open,
                            int saved_clicked, double now) {
    static const float shade[4] = {0.0f, 0.0f, 0.0f, 0.55f};
    char input_text[MULTIPLAYER_ENDPOINT_MAX + 2];
    const float s = ui->scale, pad = MENU_PANEL_PAD * s, close_sz = MAP_CLOSE_SIZE * s;
    const UiRect direct = ui_centered(ui, DIRECT_PANEL_W * s, DIRECT_PANEL_H * s);
    const UiRect close = ui_rect(direct.x + direct.w - pad - close_sz, direct.y + pad, close_sz, close_sz);
    const UiRect input = ui_rect(direct.x + pad, direct.y + 88.0f * s, direct.w - 2.0f * pad, DIRECT_INPUT_H * s);
    const UiRect join = ui_rect(direct.x + pad, direct.y + direct.h - pad - MENU_BUTTON_H * s,
                                direct.w - 2.0f * pad, MENU_BUTTON_H * s);

    if (modal_was_open) ui->clicked = saved_clicked;
    int submit = update_direct_endpoint(menu);

    ui_fill(ui_rect(0.0f, 0.0f, (float)ui->width, (float)ui->height), shade);
    ui_fill(direct, UI_COLOR_PANEL);
    ui_border(direct, MENU_EDGE(s), UI_COLOR_PANEL_EDGE);
    ui_label(ui, direct.x + pad, direct.y + pad, MENU_HEAD_SCALE, UI_COLOR_TEXT, "ПРЯМОЕ ПОДКЛЮЧЕНИЕ");

    if (ui_button(ui, close, "X", UI_BUTTON_DEFAULT) || win_escape_pressed()) {
        menu->direct_open = 0;
        win_reset_input();
        return;
    }

    ui_fill(input, UI_COLOR_BUTTON);
    ui_border(input, MENU_EDGE(s), UI_COLOR_BUTTON_EDGE);
    const char *vis = direct_endpoint_visible(ui, menu->direct_endpoint, input.w - 20.0f * s, input_text, sizeof input_text);
    ui_label(ui, input.x + 10.0f * s, input.y + (input.h - ui_text_height(ui, 1.0f)) * 0.5f,
             1.0f, menu->direct_endpoint[0] ? UI_COLOR_TEXT : UI_COLOR_TEXT_DIM, vis);

    if (ui_button(ui, join, "ЗАЙТИ", UI_BUTTON_DEFAULT)) submit = 1;
    if (submit && menu->direct_endpoint[0] != '\0') {
        multiplayer_server_browser_stop(browser);
        (void)multiplayer_connect(client, menu->direct_endpoint, now);
        menu->direct_open = 0;
        win_reset_input();
    }
}
