#include <stdio.h>

#include "map/list.h"
#include "menu/screens.h"
#include "physics/physics.h"
#include "render/beui.h"

#define FPS_UPDATE_INTERVAL 0.5
#define FPS_PANEL_MARGIN    10.0f
#define FPS_PANEL_PAD_X      8.0f
#define FPS_PANEL_PAD_Y      4.0f

#define COL_PANEL        0x1E1E24
#define COL_PANEL_EDGE   0x4A4A55
#define COL_TEXT         0xE6E6E6
#define COL_TEXT_DIM     0x8A8A96
#define COL_BUTTON       0x2A2A33
#define COL_BUTTON_HOVER 0x3A3A46
#define COL_BUTTON_EDGE  0x5A5A66
#define COL_DANGER       0x8A2A2A
#define COL_DANGER_HOVER 0xA83838

#define FS_TITLE  28
#define FS_HEAD   20
#define FS_BODY   14
#define FS_SMALL  12

#define FONT_DIR         "assets/fonts"
#define FONT_FILE        "DejaVuSans.ttf"
#define SERVER_LIST_FILE "servers.txt"

static void draw_frame(int x, int y, int w, int h, int edge, int color) {
    draw_rect(x, y, w, edge, color);
    draw_rect(x, y + h - edge, w, edge, color);
    draw_rect(x, y, edge, h, color);
    draw_rect(x + w - edge, y, edge, h, color);
}

static void centered(int w, int h, int *out_x, int *out_y) {
    *out_x = (g_screen_w - w) / 2;
    *out_y = (g_screen_h - h) / 2;
}

static int hit(int mx, int my, int x, int y, int w, int h) {
    return mx >= x && mx < x + w && my >= y && my < y + h;
}

static int draw_button(int mx, int my, int clicked,
                       int x, int y, int w, int h,
                       const char *text, int danger) {
    const int hovered = hit(mx, my, x, y, w, h);
    const int bg = danger
        ? (hovered ? COL_DANGER_HOVER : COL_DANGER)
        : (hovered ? COL_BUTTON_HOVER : COL_BUTTON);
    const int edge = (g_ui_scale > 1.5f) ? 2 : 1;

    draw_rect(x, y, w, h, bg);
    draw_frame(x, y, w, h, edge, COL_BUTTON_EDGE);

    const int tw = (int)beui_text_width(text, FS_BODY);
    const int th = (int)beui_text_height(FS_BODY);
    draw_text(x + (w - tw) / 2, y + (h - th) / 2, text, COL_TEXT, FS_BODY);

    return hovered && clicked;
}

static void draw_text_centered(int x, int y, int w, int h,
                               const char *text, int color, int font_size) {
    const int tw = (int)beui_text_width(text, font_size);
    const int th = (int)beui_text_height(font_size);
    draw_text(x + (w - tw) / 2, y + (h - th) / 2, text, color, font_size);
}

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

void fps_draw(const FpsCounter *counter) {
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

    const float s = g_ui_scale;
    const int pad_x = (int)(FPS_PANEL_PAD_X * s);
    const int pad_y = (int)(FPS_PANEL_PAD_Y * s);
    const int panel_w = (int)beui_text_width(text, FS_SMALL) + 2 * pad_x;
    const int panel_h = (int)beui_text_height(FS_SMALL) + 2 * pad_y;
    const int margin = (int)(FPS_PANEL_MARGIN * s);
    const int px = g_screen_w - margin - panel_w;
    const int py = margin;
    const int edge = (s > 1.5f) ? 2 : 1;

    draw_rect(px, py, panel_w, panel_h, COL_PANEL);
    draw_frame(px, py, panel_w, panel_h, edge, COL_PANEL_EDGE);
    draw_text(px + pad_x, py + pad_y, text, COL_TEXT, FS_SMALL);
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

Screen menu_draw_main(WinWindow *w) {
    int mx = 0, my = 0;
    win_pointer_pixels(w, &mx, &my);
    const int clicked = win_mouse_clicked(0);

    const float s = g_ui_scale;
    const int pw = (int)(MENU_PANEL_W * s);
    const int ph = (int)(MENU_MAIN_PANEL_H * s);
    const int pad = (int)(MENU_PANEL_PAD * s);
    const int edge = (s > 1.5f) ? 2 : 1;
    int px, py;
    centered(pw, ph, &px, &py);

    draw_rect(px, py, pw, ph, COL_PANEL);
    draw_frame(px, py, pw, ph, edge, COL_PANEL_EDGE);
    draw_text_centered(px, py + pad, pw, (int)(40.0f * s), "GAME3D", COL_TEXT, FS_TITLE);

    const int bw = pw - 2 * pad;
    const int bx = px + pad;
    const int bh = (int)(MENU_BUTTON_H * s);
    const int step = (int)((MENU_BUTTON_H + MENU_BUTTON_GAP) * s);
    int y = py + (int)(86.0f * s);

    if (draw_button(mx, my, clicked, bx, y, bw, bh, "Однопользовательская игра", 0))
        return SCREEN_MAP_LIST;
    y += step;
    if (draw_button(mx, my, clicked, bx, y, bw, bh, "Многопользовательская игра", 0))
        return SCREEN_MULTIPLAYER;
    y += step;
    if (draw_button(mx, my, clicked, bx, y, bw, bh, "ВЫЙТИ", 1))
        return SCREEN_QUIT;

    return SCREEN_MAIN_MENU;
}

Screen menu_draw_pause(WinWindow *w) {
    int mx = 0, my = 0;
    win_pointer_pixels(w, &mx, &my);
    const int clicked = win_mouse_clicked(0);

    const float s = g_ui_scale;
    const int pw = (int)(MENU_PANEL_W * s);
    const int ph = (int)(MENU_PAUSE_PANEL_H * s);
    const int pad = (int)(MENU_PANEL_PAD * s);
    const int edge = (s > 1.5f) ? 2 : 1;
    int px, py;
    centered(pw, ph, &px, &py);

    draw_rect(px, py, pw, ph, COL_PANEL);
    draw_frame(px, py, pw, ph, edge, COL_PANEL_EDGE);
    draw_text_centered(px, py + pad, pw, (int)(32.0f * s), "ПАУЗА", COL_TEXT, FS_HEAD);

    const int bw = pw - 2 * pad;
    const int bx = px + pad;
    const int bh = (int)(MENU_BUTTON_H * s);
    const int top_y = py + (int)(90.0f * s);
    const int bottom_y = py + ph - pad - bh;

    if (draw_button(mx, my, clicked, bx, top_y, bw, bh, "ЗАКРЫТЬ МЕНЮ", 0))
        return SCREEN_PLAYING;
    if (draw_button(mx, my, clicked, bx, bottom_y, bw, bh, "ВЫЙТИ", 1))
        return SCREEN_MAIN_MENU;

    return SCREEN_PAUSE;
}

static int clamp_scroll(int scroll, int total, int visible) {
    if (scroll < 0) scroll = 0;
    if (scroll > total - visible) scroll = total - visible;
    if (scroll < 0) scroll = 0;
    return scroll;
}

Screen menu_draw_map_list(WinWindow *w, MapMenu *menu, char *out, size_t out_size) {
    int mx = 0, my = 0;
    win_pointer_pixels(w, &mx, &my);
    const int clicked = win_mouse_clicked(0);
    const int wheel = (int)win_scroll_delta();

    const float s = g_ui_scale;
    const int pad = (int)(MENU_PANEL_PAD * s);
    const int pw = (int)(MAP_PANEL_W * s);
    int ph = (int)(MAP_PANEL_MAX_H * s);
    const int max_h = g_screen_h - (int)(MAP_PANEL_MARGIN * s);
    if (ph > max_h) ph = max_h;
    const int edge = (s > 1.5f) ? 2 : 1;

    int px, py;
    centered(pw, ph, &px, &py);

    draw_rect(px, py, pw, ph, COL_PANEL);
    draw_frame(px, py, pw, ph, edge, COL_PANEL_EDGE);
    draw_text(px + pad, py + pad, "ВЫБОР КАРТЫ", COL_TEXT, FS_HEAD);

    const int close_size = (int)(MAP_CLOSE_SIZE * s);
    if (draw_button(mx, my, clicked, px + pw - pad - close_size, py + pad,
                    close_size, close_size, "X", 0)) {
        return SCREEN_MAIN_MENU;
    }

    const int rows = menu->maps.count + 1;
    const int row_h = (int)(MAP_ROW_H * s);
    const int list_top = py + (int)(MAP_HEAD_H * s);
    const int list_bottom = py + ph - pad;

    int visible = (row_h > 0) ? ((list_bottom - list_top) / row_h) : 1;
    if (visible < 1) visible = 1;
    if (visible > rows) visible = rows;

    menu->scroll = clamp_scroll(menu->scroll, rows, visible);
    menu->scroll = clamp_scroll(menu->scroll - wheel, rows, visible);

    for (int i = 0; i < visible; i++) {
        const int row = menu->scroll + i;
        const char *label = (row == 0) ? "БЕЗ КАРТЫ" : menu->maps.names[row - 1];
        if (draw_button(mx, my, clicked,
                        px + pad, list_top + i * row_h,
                        pw - 2 * pad, row_h - (int)(4.0f * s),
                        label, 0)) {
            if (row == 0) out[0] = '\0';
            else map_list_path(&menu->maps, row - 1, out, out_size);
            return SCREEN_PLAYING;
        }
    }

    if (menu->maps.count == 0) {
        draw_text(px + pad, list_top + row_h + (int)(8.0f * s),
                  "РЯДОМ С ИГРОЙ НЕТ ФАЙЛОВ .TFM", COL_TEXT_DIM, FS_SMALL);
    } else if (rows > visible) {
        draw_text(px + pad, list_bottom + (int)(2.0f * s),
                  MAP_LIST_SCROLL_HINT, COL_TEXT_DIM, FS_SMALL);
    }
    return SCREEN_MAP_LIST;
}
