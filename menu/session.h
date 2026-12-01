#ifndef MENU_SESSION_H
#define MENU_SESSION_H

/* Игровая сессия: загрузка мира, шаг кадра игры и переходы между экранами. */

#include "menu/hud.h"
#include "menu/screens.h"
#include "physics/physics.h"
#include "render/render.h"

typedef struct {
    WinWindow window;
    Renderer renderer;
    Font *font;
    char server_file[MULTIPLAYER_SERVER_FILE_MAX + 1];
    Screen screen;
    MapMenu map_menu;
    MultiplayerClient multiplayer;
    MultiplayerServerBrowser server_browser;
    ServerMenu server_menu;
    int multiplayer_game;
    Player player;
    double last_time;
    double accumulator;
    FpsCounter fps;
} GameApp;

void app_load_world(const char *map_file);
void app_draw_world(Renderer *renderer, const WinWindow *window, const Player *player);
void app_draw_sky(Renderer *renderer, const WinWindow *window);

void app_frame_playing(GameApp *app, double frame_time);
void app_frame_menu(GameApp *app, double frame_time);

#endif /* MENU_SESSION_H */
