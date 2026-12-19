#ifndef MENU_SCREENS_H
#define MENU_SCREENS_H

/* Экраны меню на BEUI, размеры панелей, счётчик FPS и состояния списков. */

#include <stddef.h>

#include "render/beui.h"
#include "map/list.h"
#include "network/multiplayer.h"
#include "render/window.h"

typedef enum {
    SCREEN_MAIN_MENU = 0,
    SCREEN_MAP_LIST,
    SCREEN_MULTIPLAYER,
    SCREEN_PLAYING,
    SCREEN_PAUSE,
    SCREEN_QUIT
} Screen;

/* Размеры (в «логических» пикселях; умножаются на g_ui_scale в menu_multi.c). */
#define FONT_PIXEL_SIZE     32.0f
#define MENU_PANEL_W        540.0f
#define MENU_PANEL_PAD       24.0f
#define MENU_BUTTON_H        44.0f
#define MENU_BUTTON_GAP      12.0f
#define MENU_MAIN_PANEL_H   300.0f
#define MENU_MULTI_PANEL_H  520.0f
#define MENU_PAUSE_PANEL_H  230.0f
#define MENU_TITLE_SCALE      1.6f
#define MENU_HEAD_SCALE       1.3f
#define MENU_EDGE(s)          (((s) > 1.5f) ? 2.0f : 1.0f)

#define MAP_PANEL_W         460.0f
#define MAP_PANEL_MAX_H     460.0f
#define MAP_PANEL_MARGIN     40.0f
#define MAP_HEAD_H           70.0f
#define MAP_ROW_H            36.0f
#define MAP_CLOSE_SIZE       28.0f
#define MAP_LIST_SCROLL_HINT "КРУТИТЕ КОЛЕСО МЫШИ"

#define DIRECT_PANEL_W      460.0f
#define DIRECT_PANEL_H      230.0f
#define DIRECT_INPUT_H       44.0f

typedef struct {
    double sample_start;
    int frames;
    int value;
} FpsCounter;

typedef struct {
    MapList maps;
    int scroll;
} MapMenu;

typedef struct {
    int scroll;
    int direct_open;
    char direct_endpoint[MULTIPLAYER_ENDPOINT_MAX + 1];
    IObject *direct_close;   /* кнопка «X» в модалке */
    IObject *direct_join;    /* кнопка «ЗАЙТИ» в модалке */
} ServerMenu;

/* FPS — общий для всех экранов. */
void fps_init(FpsCounter *counter, double now);
void fps_update(FpsCounter *counter, double now);
void fps_draw(const FpsCounter *counter);

/* Пути/шрифты — общие. */
const char *app_find_font(char *out, size_t out_size);
void app_server_list_path(char *out, size_t out_size);

/* Экраны. */
Screen menu_draw_main(WinWindow *w);
Screen menu_draw_pause(WinWindow *w);
Screen menu_draw_map_list(WinWindow *w, MapMenu *menu, char *out, size_t out_size);
Screen menu_draw_multiplayer(WinWindow *w, MultiplayerClient *client,
                             MultiplayerServerBrowser *browser,
                             ServerMenu *menu, const char *server_file, double now);

#endif /* MENU_SCREENS_H */
