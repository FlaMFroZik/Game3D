/* menu/menu_multi.c — экран мультиплеера на BEUI. */
#include "menu/screens.h"
#include "render/beui.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Глобальный масштаб UI. Задаётся в main.c. */
extern float g_ui_scale;

/* Цвета. */
#define COL_PANEL        0x1E1E24
#define COL_PANEL_EDGE   0x4A4A55
#define COL_TEXT         0xE6E6E6
#define COL_TEXT_DIM     0x8A8A96
#define COL_BUTTON       0x2A2A33
#define COL_BUTTON_EDGE  0x5A5A66
#define COL_DANGER       0x8A2A2A

/* Размеры шрифтов (в пикселях). */
#define FS_HEAD   20
#define FS_BODY   14
#define FS_SMALL  12

/* --- утилиты --- */

static void draw_frame(int x, int y, int w, int h, int edge, int color)
{
    draw_rect(x, y, w, edge, color);
    draw_rect(x, y + h - edge, w, edge, color);
    draw_rect(x, y, edge, h, color);
    draw_rect(x + w - edge, y, edge, h, color);
}

static void centered(int w, int h, int *out_x, int *out_y)
{
    *out_x = (g_screen_w - w) / 2;
    *out_y = (g_screen_h - h) / 2;
}

static int text_w(const char *s, int font_size)
{
    return (int)((float)strlen(s) * (float)font_size * 0.55f);
}

static void draw_button_manual(int x, int y, int w, int h,
                               const char *text, int bg, int edge, int fg)
{
    draw_rect(x, y, w, h, bg);
    draw_frame(x, y, w, h, 2, edge);
    int tw = text_w(text, FS_BODY);
    draw_text(x + (w - tw) / 2, y + (h - FS_BODY) / 2, text, fg, FS_BODY);
}

static int hit(int mx, int my, int x, int y, int w, int h)
{
    return mx >= x && mx < x + w && my >= y && my < y + h;
}

/* --- прямой коннект --- */

static int direct_endpoint_char(int cp)
{
    return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
    (cp >= '0' && cp <= '9') || cp == '.' || cp == ':' ||
    cp == '-' || cp == '_' || cp == '[' || cp == ']' || cp == '%';
}

static int update_direct_endpoint(ServerMenu *menu)
{
    int submit = 0, event;
    while((event = win_text_event()) != 0){
        const size_t len = strlen(menu->direct_endpoint);
        if(event == WIN_TEXT_BACKSPACE){
            if(len > 0) menu->direct_endpoint[len - 1] = '\0';
        } else if(event == WIN_TEXT_ENTER){
            submit = 1;
        } else if(direct_endpoint_char(event) && len < MULTIPLAYER_ENDPOINT_MAX){
            menu->direct_endpoint[len] = (char)event;
            menu->direct_endpoint[len + 1] = '\0';
        }
    }
    return submit;
}

static const char *direct_endpoint_visible(const char *endpoint,
                                           float max_w, char *out, size_t out_size)
{
    if(endpoint[0] == '\0') return "IP:PORT";
    const char *start = endpoint;
    while(start[0] != '\0'){
        snprintf(out, out_size, "%s|", start);
        if((float)text_w(out, FS_BODY) <= max_w) return out;
        start++;
    }
    snprintf(out, out_size, "|");
    return out;
}

/* --- модалка прямого подключения --- */

static void direct_modal_open(ServerMenu *menu)
{
    const float s = g_ui_scale;
    int pw = (int)(DIRECT_PANEL_W * s);
    int ph = (int)(DIRECT_PANEL_H * s);
    int px, py;
    centered(pw, ph, &px, &py);

    int pad = (int)(MENU_PANEL_PAD * s);
    int close_sz = (int)(MAP_CLOSE_SIZE * s);

    menu->direct_close = Button(px + pw - pad - close_sz, py + pad,
                                200, close_sz, close_sz, "X", COL_DANGER);

    int in_w = pw - 2 * pad;
    int join_h = (int)(MENU_BUTTON_H * s);
    menu->direct_join = Button(px + pad, py + ph - pad - join_h,
                               201, in_w, join_h, "ЗАЙТИ", COL_BUTTON);
}

static void direct_modal_close(ServerMenu *menu)
{
    if(menu->direct_close){ object_remove(menu->direct_close); menu->direct_close = NULL; }
    if(menu->direct_join) { object_remove(menu->direct_join);  menu->direct_join  = NULL; }
    menu->direct_open = 0;
}

static int draw_direct_modal(WinWindow *w, MultiplayerClient *client,
                             MultiplayerServerBrowser *browser,
                             ServerMenu *menu, double now)
{
    const float s = g_ui_scale;
    int pw = (int)(DIRECT_PANEL_W * s);
    int ph = (int)(DIRECT_PANEL_H * s);
    int px, py;
    centered(pw, ph, &px, &py);
    int pad = (int)(MENU_PANEL_PAD * s);

    draw_rect(0, 0, g_screen_w, g_screen_h, 0x000000);
    draw_rect(px, py, pw, ph, COL_PANEL);
    draw_frame(px, py, pw, ph, 2, COL_PANEL_EDGE);

    draw_text(px + pad, py + pad, "ПРЯМОЕ ПОДКЛЮЧЕНИЕ", COL_TEXT, FS_HEAD);

    int in_x = px + pad;
    int in_y = py + (int)(88.0f * s);
    int in_w = pw - 2 * pad;
    int in_h = (int)(DIRECT_INPUT_H * s);
    draw_rect(in_x, in_y, in_w, in_h, COL_BUTTON);
    draw_frame(in_x, in_y, in_w, in_h, 2, COL_BUTTON_EDGE);

    char vis_buf[256];
    const char *vis = direct_endpoint_visible(menu->direct_endpoint,
                                              (float)in_w - 20.0f * s,
                                              vis_buf, sizeof vis_buf);
    draw_text(in_x + (int)(10.0f * s), in_y + (in_h - FS_BODY) / 2,
              vis, menu->direct_endpoint[0] ? COL_TEXT : COL_TEXT_DIM, FS_BODY);

    int submit = update_direct_endpoint(menu);

    int mx = 0, my = 0;
    win_pointer_pixels(w, &mx, &my);
    int clicked = win_mouse_clicked(0);

    int close_x = px + pw - pad - (int)(MAP_CLOSE_SIZE * s);
    int close_y = py + pad;
    int close_sz = (int)(MAP_CLOSE_SIZE * s);

    int join_x = px + pad;
    int join_y = py + ph - pad - (int)(MENU_BUTTON_H * s);
    int join_w = in_w;
    int join_h = (int)(MENU_BUTTON_H * s);

    if(clicked && hit(mx, my, close_x, close_y, close_sz, close_sz)){
        direct_modal_close(menu);
        win_reset_input();
        return 0;
    }
    if(win_escape_pressed()){
        direct_modal_close(menu);
        win_reset_input();
        return 0;
    }
    if(clicked && hit(mx, my, join_x, join_y, join_w, join_h))
        submit = 1;

    if(submit && menu->direct_endpoint[0] != '\0'){
        multiplayer_server_browser_stop(browser);
        (void)multiplayer_connect(client, menu->direct_endpoint, now);
        direct_modal_close(menu);
        win_reset_input();
    }
    return 1;
}

/* --- строки серверов --- */

static void draw_server_rows(MultiplayerClient *client,
                             MultiplayerServerBrowser *browser,
                             const ServerMenu *menu,
                             int panel_x, int panel_y,
                             const MultiplayerServerEntry *servers,
                             int server_count, double now)
{
    const float s = g_ui_scale;
    const int pad = (int)(MENU_PANEL_PAD * s);
    const int rows_visible = 6;
    const int row_h = (int)(34.0f * s);
    const int list_top = panel_y + (int)(148.0f * s);

    (void)client; (void)browser; (void)now;

    if(server_count == 0){
        draw_text(panel_x + pad, list_top + (int)(10.0f * s),
                  "НЕТ КОРРЕКТНЫХ ОТВЕТОВ [1]", COL_TEXT_DIM, FS_SMALL);
        return;
    }

    const int vis = (server_count - menu->scroll < rows_visible)
    ? server_count - menu->scroll : rows_visible;
    for(int i = 0; i < vis; i++){
        const MultiplayerServerEntry *e = &servers[menu->scroll + i];
        int rx = panel_x + pad;
        int ry = list_top + i * row_h;
        int rw = (int)(MENU_PANEL_W * s) - 2 * pad;
        int rh = row_h - (int)(4.0f * s);
        char text[160];
        snprintf(text, sizeof text, "%.18s  %.9s  %u/%u  %.10s",
                 e->endpoint, e->info.name, (unsigned)e->info.players,
                 (unsigned)e->info.max_players, e->info.map);
        draw_button_manual(rx, ry, rw, rh, text, COL_BUTTON, COL_BUTTON_EDGE, COL_TEXT);
    }

    if(server_count > rows_visible){
        draw_text(panel_x + pad, list_top + rows_visible * row_h + (int)(2.0f * s),
                  MAP_LIST_SCROLL_HINT, COL_TEXT_DIM, FS_SMALL);
    }
}

/* --- основной экран --- */

Screen menu_draw_multiplayer(WinWindow *w, MultiplayerClient *client,
                             MultiplayerServerBrowser *browser,
                             ServerMenu *menu, const char *server_file, double now)
{
    const float s = g_ui_scale;
    const int pad = (int)(MENU_PANEL_PAD * s);
    int pw = (int)(MENU_PANEL_W * s);
    int ph = (int)(MENU_MULTI_PANEL_H * s);
    int px, py;
    centered(pw, ph, &px, &py);

    int server_count = 0;
    const MultiplayerServerEntry *servers =
    multiplayer_server_browser_entries(browser, &server_count);

    draw_rect(px, py, pw, ph, COL_PANEL);
    draw_frame(px, py, pw, ph, 2, COL_PANEL_EDGE);

    draw_text(px + pad, py + pad, "МНОГОПОЛЬЗОВАТЕЛЬСКАЯ ИГРА", COL_TEXT, FS_HEAD);
    draw_text(px + pad, py + (int)(78.0f * s),
              "ПОИСК UDP-СЕРВЕРОВ В ЛОКАЛЬНОЙ СЕТИ", COL_TEXT_DIM, FS_SMALL);
    draw_text(px + pad, py + (int)(100.0f * s),
              (client->state == MULTIPLAYER_IDLE)
              ? multiplayer_server_browser_status(browser)
              : multiplayer_status(client),
              COL_TEXT, FS_BODY);

    char text[160];
    snprintf(text, sizeof text, "ДОСТУПНЫЕ СЕРВЕРЫ: %d", server_count);
    draw_text(px + pad, py + (int)(124.0f * s), text, COL_TEXT_DIM, FS_SMALL);

    draw_server_rows(client, browser, menu, px, py, servers, server_count, now);
    draw_text(px + pad, py + (int)(382.0f * s),
              "ПОСЛЕ LAN ПРОВЕРЯЕТСЯ ФАЙЛ SERVERS.TXT", COL_TEXT_DIM, FS_SMALL);

    int bx = px + pad;
    int bw = pw - 2 * pad;
    int bh = (int)(MENU_BUTTON_H * s);
    int by_direct = py + (int)(400.0f * s);
    draw_button_manual(bx, by_direct, bw, bh, "ПОДКЛЮЧИТЬСЯ НАПРЯМУЮ",
                       COL_BUTTON, COL_BUTTON_EDGE, COL_TEXT);

    int fy = py + ph - pad - bh;
    int gap = (int)(10.0f * s);
    int fw = (bw - gap) / 2;
    draw_button_manual(bx, fy, fw, bh, "ОБНОВИТЬ", COL_BUTTON, COL_BUTTON_EDGE, COL_TEXT);
    draw_button_manual(bx + fw + gap, fy, fw, bh, "НАЗАД", COL_DANGER, COL_BUTTON_EDGE, COL_TEXT);

    int mx = 0, my = 0;
    win_pointer_pixels(w, &mx, &my);
    int clicked = win_mouse_clicked(0);

    float wheel = win_scroll_delta();
    if(wheel != 0.0f){
        const int rows_visible = 6;
        menu->scroll -= (int)wheel;
        if(menu->scroll < 0) menu->scroll = 0;
        if(menu->scroll > server_count - rows_visible)
            menu->scroll = server_count - rows_visible;
        if(menu->scroll < 0) menu->scroll = 0;
    }

    if(menu->direct_open){
        draw_direct_modal(w, client, browser, menu, now);
        return SCREEN_MULTIPLAYER;
    }

    if(clicked){
        if(hit(mx, my, bx, by_direct, bw, bh)){
            menu->direct_open = 1;
            menu->direct_endpoint[0] = '\0';
            direct_modal_open(menu);
            win_reset_input();
            return SCREEN_MULTIPLAYER;
        }
        if(hit(mx, my, bx, fy, fw, bh)){
            multiplayer_disconnect(client);
            menu->scroll = 0;
            (void)multiplayer_server_browser_start(browser, server_file, now);
        }
        if(hit(mx, my, bx + fw + gap, fy, fw, bh))
            return SCREEN_MAIN_MENU;

        if(server_count > 0){
            const int rows_visible = 6;
            const int row_h = (int)(34.0f * s);
            const int list_top = py + (int)(148.0f * s);
            const int vis = (server_count - menu->scroll < rows_visible)
            ? server_count - menu->scroll : rows_visible;
            for(int i = 0; i < vis; i++){
                int rx = px + pad;
                int ry = list_top + i * row_h;
                int rw = pw - 2 * pad;
                int rh = row_h - (int)(4.0f * s);
                if(hit(mx, my, rx, ry, rw, rh)){
                    const MultiplayerServerEntry *e = &servers[menu->scroll + i];
                    multiplayer_server_browser_stop(browser);
                    (void)multiplayer_connect(client, e->endpoint, now);
                    break;
                }
            }
        }
    }

    return SCREEN_MULTIPLAYER;
}
