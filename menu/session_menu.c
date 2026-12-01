#include <stdio.h>

#include "map/map.h"
#include "menu/session.h"

static void start_game(GameApp *app, const char *chosen_map, int mp) {
    app->multiplayer_game = mp;
    app_load_world(chosen_map);
    phys_init(&app->player);
    app->accumulator = 0.0;
    app->last_time = win_time_seconds();
    win_mouse_capture(1);
    win_reset_input();
}

static void apply_transition(GameApp *app, Screen next, const char *chosen_map) {
    if (app->screen == SCREEN_MAP_LIST && next == SCREEN_PLAYING) {
        start_game(app, chosen_map, 0);
    } else if (app->screen == SCREEN_MULTIPLAYER && next == SCREEN_PLAYING) {
        start_game(app, chosen_map, 1);
    } else if (app->screen == SCREEN_MULTIPLAYER && next == SCREEN_MAIN_MENU) {
        multiplayer_server_browser_stop(&app->server_browser);
        multiplayer_disconnect(&app->multiplayer);
        win_reset_input();
    } else if (app->screen == SCREEN_PAUSE && next == SCREEN_PLAYING) {
        app->accumulator = 0.0;
        app->last_time = win_time_seconds();
        win_mouse_capture(1);
        win_reset_input();
    } else if (app->screen == SCREEN_PAUSE && next == SCREEN_MAIN_MENU) {
        if (app->multiplayer_game) multiplayer_disconnect(&app->multiplayer);
        app->multiplayer_game = 0;
        map_free();
        win_mouse_capture(0);
        win_reset_input();
    } else if (next != app->screen) {
        win_reset_input();
    }
}

static Screen handle_escape(GameApp *app, Screen next) {
    if (!win_escape_pressed()) return next;
    switch (next) {
        case SCREEN_MAP_LIST:    next = SCREEN_MAIN_MENU; break;
        case SCREEN_MULTIPLAYER:
            multiplayer_server_browser_stop(&app->server_browser);
            multiplayer_disconnect(&app->multiplayer);
            next = SCREEN_MAIN_MENU;
            break;
        case SCREEN_PAUSE:       next = SCREEN_PLAYING; break;
        case SCREEN_MAIN_MENU:   next = SCREEN_QUIT; break;
        default: break;
    }
    win_reset_input();
    return next;
}

void app_frame_menu(GameApp *app, double frame_time) {
    if (app->screen == SCREEN_PAUSE) app_draw_world(&app->renderer, &app->window, &app->player);
    else app_draw_sky(&app->renderer, &app->window);

    Ui ui;
    menu_frame_begin(&ui, &app->window, app->font);
    Screen next = app->screen;
    char chosen_map[MAP_LIST_PATH_MAX] = {0};

    if (app->screen == SCREEN_MAIN_MENU) {
        next = menu_draw_main(&ui);
        if (next == SCREEN_MAP_LIST) { map_list_scan(&app->map_menu.maps, map_list_game_dir()); app->map_menu.scroll = 0; }
        else if (next == SCREEN_MULTIPLAYER) { app->server_menu.scroll = 0; (void)multiplayer_server_browser_start(&app->server_browser, app->server_file, frame_time); }
    } else if (app->screen == SCREEN_MAP_LIST) {
        next = menu_draw_map_list(&ui, &app->map_menu, chosen_map, sizeof chosen_map);
    } else if (app->screen == SCREEN_MULTIPLAYER) {
        multiplayer_server_browser_update(&app->server_browser, frame_time);
        multiplayer_update(&app->multiplayer, frame_time);
        next = menu_draw_multiplayer(&ui, &app->multiplayer, &app->server_browser, &app->server_menu, app->server_file, frame_time);
        if (multiplayer_is_joined(&app->multiplayer)) {
            const MultiplayerServerInfo *info = multiplayer_server_info(&app->multiplayer);
            if (info->map[0] != '\0') snprintf(chosen_map, sizeof chosen_map, "%s", info->map);
            multiplayer_server_browser_stop(&app->server_browser);
            next = SCREEN_PLAYING;
        }
    } else if (app->screen == SCREEN_PAUSE) {
        next = menu_draw_pause(&ui);
    }

    fps_draw(&ui, &app->fps);
    ui_frame_end();
    win_swap(&app->window);

    apply_transition(app, next, chosen_map);
    app->screen = handle_escape(app, next);
}
