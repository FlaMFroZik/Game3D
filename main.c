#include <stdio.h>
#include <string.h>

#include "map/gen.h"
#include "map/map.h"
#include "menu/screens.h"
#include "model/prefab.h"
#include "physics/physics.h"
#include "render/font.h"
#include "render/render.h"

#define WINDOW_WIDTH    800
#define WINDOW_HEIGHT   600
#define MAX_FRAME_DELTA 0.2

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
    Player prev_player;
    Player player;
    double last_time;
    double accumulator;
    FpsCounter fps;
} GameApp;

static void read_input(PlayerInput *in) {
    in->forward = (float)(win_key_down(WIN_KEY_W) - win_key_down(WIN_KEY_S));
    in->strafe  = (float)(win_key_down(WIN_KEY_D) - win_key_down(WIN_KEY_A));
    in->jump    = win_key_down(WIN_KEY_SPACE);
    in->run     = win_key_down(WIN_KEY_SHIFT);
}

static void load_world(const char *map_file) {
    map_init();
    if (map_file && map_file[0] != '\0' && !map_load(map_file)) {
        printf("Fallback to procedural terrain generation.\n");
    }
    gen_init();
}

static void draw_world(Renderer *renderer, const WinWindow *window, const Player *player) {
    int width, height;
    win_size(window, &width, &height);
    if (!map_is_custom()) {
        gen_set_view_radius(render_view_radius(player));
        gen_update_chunks(player->x, player->z);
    }
    render_clear(renderer);
    render_camera(renderer, player, width, height);
    render_world(renderer, player);
}

static void draw_sky(Renderer *renderer, const WinWindow *window) {
    int width, height;
    win_size(window, &width, &height);
    if (width <= 0 || height <= 0) { width = 1; height = 1; }
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);  glLoadIdentity();
    render_clear(renderer);
}

static double current_ptt_ms(const GameApp *app) {
    return app->multiplayer_game ? multiplayer_ptt_ms(&app->multiplayer) : CLIENT_DEFAULT_PTT;
}

static void frame_playing(GameApp *app, double frame_time) {
    double mouse_dx = 0.0, mouse_dy = 0.0;
    win_mouse_delta(&mouse_dx, &mouse_dy);
    phys_look(&app->player, (float)mouse_dx * PHYS_MOUSE_SENSITIVITY,
                            -(float)mouse_dy * PHYS_MOUSE_SENSITIVITY);

    if (app->multiplayer_game) multiplayer_update(&app->multiplayer, frame_time);

    double delta = frame_time - app->last_time;
    app->last_time = frame_time;
    if (delta > MAX_FRAME_DELTA) delta = MAX_FRAME_DELTA;
    if (delta < 0.0) delta = 0.0;
    app->accumulator += delta;

    for (;;) {
        const double step = client_tick_step();
        if (app->accumulator < step) break;

        client_tick_update(current_ptt_ms(app));
        const double tick_dt = client_tick_step();

        app->prev_player = app->player;
        PlayerInput in;
        read_input(&in);
        phys_update(&app->player, &in, tick_dt);
        app->accumulator = (app->accumulator > tick_dt) ? (app->accumulator - tick_dt) : 0.0;
    }

    const double step = client_tick_step();
    const Player view = phys_lerp_player(&app->prev_player, &app->player,
                                         (step > 0.0) ? (app->accumulator / step) : 1.0);

    if (app->multiplayer_game) {
        float lx, ly, lz;
        phys_view_dir(&view, &lx, &ly, &lz);
        multiplayer_send_transform(&app->multiplayer,
            view.x, view.y, view.z, lx, ly, lz, frame_time);
        multiplayer_request_visible_players(&app->multiplayer, frame_time);
    }

    draw_world(&app->renderer, &app->window, &view);
    if (app->multiplayer_game) {
        int count = 0;
        const MultiplayerRemotePlayer *rem =
            multiplayer_sample_remote_players(&app->multiplayer, frame_time, &count);
        render_remote_players(rem, count);
    }

    if (win_escape_pressed()) {
        app->screen = SCREEN_PAUSE;
        win_mouse_capture(0);
        win_reset_input();
    }

    int w, h;
    win_size(&app->window, &w, &h);
    beui_frame_begin(app->font, w, h);
    fps_draw(&app->fps);
    beui_frame_end();
    win_swap(&app->window);
}

static void start_game(GameApp *app, const char *chosen_map, int mp) {
    app->multiplayer_game = mp;
    if (!mp) client_tick_reset();
    else client_tick_update(multiplayer_ptt_ms(&app->multiplayer));
    load_world(chosen_map);
    phys_init(&app->player);
    app->prev_player = app->player;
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
        client_tick_reset();
        win_reset_input();
    } else if (app->screen == SCREEN_PAUSE && next == SCREEN_PLAYING) {
        app->prev_player = app->player;
        app->accumulator = 0.0;
        app->last_time = win_time_seconds();
        win_mouse_capture(1);
        win_reset_input();
    } else if (app->screen == SCREEN_PAUSE && next == SCREEN_MAIN_MENU) {
        if (app->multiplayer_game) multiplayer_disconnect(&app->multiplayer);
        app->multiplayer_game = 0;
        client_tick_reset();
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
        case SCREEN_MAP_LIST: next = SCREEN_MAIN_MENU; break;
        case SCREEN_MULTIPLAYER:
            multiplayer_server_browser_stop(&app->server_browser);
            multiplayer_disconnect(&app->multiplayer);
            client_tick_reset();
            next = SCREEN_MAIN_MENU;
            break;
        case SCREEN_PAUSE:     next = SCREEN_PLAYING; break;
        case SCREEN_MAIN_MENU: next = SCREEN_QUIT; break;
        default: break;
    }
    win_reset_input();
    return next;
}

static void frame_menu(GameApp *app, double frame_time) {
    if (app->screen == SCREEN_PAUSE) draw_world(&app->renderer, &app->window, &app->player);
    else draw_sky(&app->renderer, &app->window);

    int w, h;
    win_size(&app->window, &w, &h);
    beui_frame_begin(app->font, w, h);
    Screen next = app->screen;
    char chosen_map[MAP_LIST_PATH_MAX] = {0};

    if (app->screen == SCREEN_MAIN_MENU) {
        next = menu_draw_main(&app->window);
        if (next == SCREEN_MAP_LIST) {
            map_list_scan(&app->map_menu.maps, map_list_game_dir());
            app->map_menu.scroll = 0;
        } else if (next == SCREEN_MULTIPLAYER) {
            app->server_menu.scroll = 0;
            (void)multiplayer_server_browser_start(&app->server_browser, app->server_file, frame_time);
        }
    } else if (app->screen == SCREEN_MAP_LIST) {
        next = menu_draw_map_list(&app->window, &app->map_menu, chosen_map, sizeof chosen_map);
    } else if (app->screen == SCREEN_MULTIPLAYER) {
        multiplayer_server_browser_update(&app->server_browser, frame_time);
        multiplayer_update(&app->multiplayer, frame_time);
        next = menu_draw_multiplayer(&app->window, &app->multiplayer, &app->server_browser,
                                     &app->server_menu, app->server_file, frame_time);
        if (multiplayer_is_joined(&app->multiplayer)) {
            const MultiplayerServerInfo *info = multiplayer_server_info(&app->multiplayer);
            if (info->map[0] != '\0') snprintf(chosen_map, sizeof chosen_map, "%s", info->map);
            multiplayer_server_browser_stop(&app->server_browser);
            next = SCREEN_PLAYING;
        }
    } else if (app->screen == SCREEN_PAUSE) {
        next = menu_draw_pause(&app->window);
    }

    fps_draw(&app->fps);
    beui_frame_end();
    win_swap(&app->window);

    apply_transition(app, next, chosen_map);
    app->screen = handle_escape(app, next);
}

int main(void) {
    GameApp app;
    memset(&app, 0, sizeof app);

    if (!win_init(&app.window, WINDOW_WIDTH, WINDOW_HEIGHT, "Game3D")) return 1;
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
    client_tick_reset();
    phys_init(&app.player);
    app.prev_player = app.player;

    app.last_time = win_time_seconds();
    fps_init(&app.fps, app.last_time);

    while (app.screen != SCREEN_QUIT && !win_poll(&app.window)) {
        const double frame_time = win_time_seconds();
        fps_update(&app.fps, frame_time);
        if (app.screen == SCREEN_PLAYING) frame_playing(&app, frame_time);
        else frame_menu(&app, frame_time);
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
