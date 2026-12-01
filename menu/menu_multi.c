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

static void draw_direct_modal(Ui *ui, MultiplayerClient *client,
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

static void clamp_server_scroll(ServerMenu *menu, int count, int rows_visible, float wheel) {
    if (menu->scroll < 0) menu->scroll = 0;
    if (menu->scroll > count - rows_visible) menu->scroll = count - rows_visible;
    if (menu->scroll < 0) menu->scroll = 0;
    menu->scroll -= (int)wheel;
    if (menu->scroll < 0) menu->scroll = 0;
    if (menu->scroll > count - rows_visible) menu->scroll = count - rows_visible;
    if (menu->scroll < 0) menu->scroll = 0;
}

static void draw_server_rows(Ui *ui, MultiplayerClient *client,
                             MultiplayerServerBrowser *browser,
                             const ServerMenu *menu, UiRect panel,
                             const MultiplayerServerEntry *servers,
                             int server_count, double now) {
    const float s = ui->scale, pad = MENU_PANEL_PAD * s;
    const int rows_visible = 6;
    const float row_h = 34.0f * s, list_top = panel.y + 148.0f * s;
    char text[160];

    if (server_count == 0) {
        ui_label(ui, panel.x + pad, list_top + 10.0f * s, 0.88f,
                 UI_COLOR_TEXT_DIM, "НЕТ КОРРЕКТНЫХ ОТВЕТОВ [1]");
        return;
    }

    const int vis = (server_count - menu->scroll < rows_visible)
                  ? server_count - menu->scroll : rows_visible;
    for (int i = 0; i < vis; i++) {
        const MultiplayerServerEntry *e = &servers[menu->scroll + i];
        const UiRect row = ui_rect(panel.x + pad, list_top + (float)i * row_h,
                                   panel.w - 2.0f * pad, row_h - 4.0f * s);
        snprintf(text, sizeof text, "%.18s  %.9s  %u/%u  %.10s",
                 e->endpoint, e->info.name, (unsigned)e->info.players,
                 (unsigned)e->info.max_players, e->info.map);
        if (ui_button(ui, row, text, UI_BUTTON_DEFAULT)) {
            multiplayer_server_browser_stop(browser);
            (void)multiplayer_connect(client, e->endpoint, now);
        }
    }
    if (server_count > rows_visible) {
        ui_label(ui, panel.x + pad, list_top + rows_visible * row_h + 2.0f * s,
                 0.72f, UI_COLOR_TEXT_DIM, MAP_LIST_SCROLL_HINT);
    }
}

Screen menu_draw_multiplayer(Ui *ui, MultiplayerClient *client,
                             MultiplayerServerBrowser *browser,
                             ServerMenu *menu, const char *server_file, double now) {
    const float s = ui->scale, pad = MENU_PANEL_PAD * s;
    const UiRect panel = ui_centered(ui, MENU_PANEL_W * s, MENU_MULTI_PANEL_H * s);
    int server_count = 0;
    const MultiplayerServerEntry *servers = multiplayer_server_browser_entries(browser, &server_count);
    const int modal_was_open = menu->direct_open, saved_clicked = ui->clicked;
    char text[160];

    if (modal_was_open) ui->clicked = 0;

    ui_fill(panel, UI_COLOR_PANEL);
    ui_border(panel, MENU_EDGE(s), UI_COLOR_PANEL_EDGE);
    ui_label_in(ui, ui_rect(panel.x, panel.y + pad, panel.w, 34.0f * s),
                MENU_HEAD_SCALE, UI_COLOR_TEXT, "МНОГОПОЛЬЗОВАТЕЛЬСКАЯ ИГРА");
    ui_label(ui, panel.x + pad, panel.y + 78.0f * s, 0.8f, UI_COLOR_TEXT_DIM, "ПОИСК UDP-СЕРВЕРОВ В ЛОКАЛЬНОЙ СЕТИ");
    ui_label(ui, panel.x + pad, panel.y + 100.0f * s, 0.88f, UI_COLOR_TEXT,
             (client->state == MULTIPLAYER_IDLE) ? multiplayer_server_browser_status(browser) : multiplayer_status(client));
    snprintf(text, sizeof text, "ДОСТУПНЫЕ СЕРВЕРЫ: %d", server_count);
    ui_label(ui, panel.x + pad, panel.y + 124.0f * s, 0.82f, UI_COLOR_TEXT_DIM, text);

    clamp_server_scroll(menu, server_count, 6, ui->wheel);
    draw_server_rows(ui, client, browser, menu, panel, servers, server_count, now);
    ui_label(ui, panel.x + pad, panel.y + 382.0f * s, 0.76f, UI_COLOR_TEXT_DIM, "ПОСЛЕ LAN ПРОВЕРЯЕТСЯ ФАЙЛ SERVERS.TXT");

    const float bw = panel.w - 2.0f * pad, bx = panel.x + pad;
    if (ui_button(ui, ui_rect(bx, panel.y + 400.0f * s, bw, MENU_BUTTON_H * s), "ПОДКЛЮЧИТЬСЯ НАПРЯМУЮ", UI_BUTTON_DEFAULT)) {
        menu->direct_open = 1; menu->direct_endpoint[0] = '\0'; win_reset_input(); ui->clicked = 0;
    }

    const float fy = panel.y + panel.h - pad - MENU_BUTTON_H * s, gap = 10.0f * s, fw = (bw - gap) * 0.5f;
    if (ui_button(ui, ui_rect(bx, fy, fw, MENU_BUTTON_H * s), "ОБНОВИТЬ", UI_BUTTON_DEFAULT)) {
        multiplayer_disconnect(client); menu->scroll = 0; (void)multiplayer_server_browser_start(browser, server_file, now);
    }
    if (ui_button(ui, ui_rect(bx + fw + gap, fy, fw, MENU_BUTTON_H * s), "НАЗАД", UI_BUTTON_DANGER)) return SCREEN_MAIN_MENU;

    if (menu->direct_open) draw_direct_modal(ui, client, browser, menu, modal_was_open, saved_clicked, now);
    return SCREEN_MULTIPLAYER;
}
