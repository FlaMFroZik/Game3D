#include <stdio.h>
#include <string.h>

#include "map/map.h"
#include "menu/session.h"
#include "model/prefab.h"

#define WINDOW_WIDTH  800
#define WINDOW_HEIGHT 600

int main(void) {
    GameApp app;
    memset(&app, 0, sizeof app);

    if (!win_init(&app.window, WINDOW_WIDTH, WINDOW_HEIGHT, "Game3D")) {
        return 1;
    }

    if (!render_init(&app.renderer, NULL)) {
        fprintf(stderr, "Failed to create the built-in texture.\n");
        render_shutdown(&app.renderer);
        win_shutdown(&app.window);
        return 1;
    }
    render_setup_gl();
    prefab_init();

    char font_path[MAP_LIST_PATH_MAX];
    if (!app_find_font(font_path, sizeof font_path)) {
        fprintf(stderr, "Cannot find font DejaVuSans.ttf next to the game.\n");
        prefab_shutdown();
        render_shutdown(&app.renderer);
        win_shutdown(&app.window);
        return 1;
    }

    app.font = font_create(font_path, FONT_PIXEL_SIZE);
    if (!app.font) {
        prefab_shutdown();
        render_shutdown(&app.renderer);
        win_shutdown(&app.window);
        return 1;
    }

    app_server_list_path(app.server_file, sizeof app.server_file);
    app.screen = SCREEN_MAIN_MENU;
    multiplayer_init(&app.multiplayer);
    multiplayer_server_browser_init(&app.server_browser);
    phys_init(&app.player);

    app.last_time = win_time_seconds();
    fps_init(&app.fps, app.last_time);

    while (app.screen != SCREEN_QUIT && !win_poll(&app.window)) {
        const double frame_time = win_time_seconds();
        fps_update(&app.fps, frame_time);

        if (app.screen == SCREEN_PLAYING) {
            app_frame_playing(&app, frame_time);
        } else {
            app_frame_menu(&app, frame_time);
        }
    }

    multiplayer_server_browser_stop(&app.server_browser);
    multiplayer_disconnect(&app.multiplayer);
    map_free();
    prefab_shutdown();
    font_destroy(app.font);
    render_shutdown(&app.renderer);
    win_shutdown(&app.window);
    return 0;
}
