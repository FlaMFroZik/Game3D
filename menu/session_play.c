#include <stdio.h>

#include "map/gen.h"
#include "map/map.h"
#include "menu/session.h"

#define PHYSICS_HZ      60.0
#define PHYSICS_STEP    (1.0 / PHYSICS_HZ)
#define MAX_FRAME_DELTA 0.2

static void read_input(PlayerInput *in) {
    in->forward = (float)(win_key_down(WIN_KEY_W) - win_key_down(WIN_KEY_S));
    in->strafe  = (float)(win_key_down(WIN_KEY_D) - win_key_down(WIN_KEY_A));
    in->jump    = win_key_down(WIN_KEY_SPACE);
    in->run     = win_key_down(WIN_KEY_SHIFT);
}

void app_load_world(const char *map_file) {
    map_init();
    if (map_file && map_file[0] != '\0' && !map_load(map_file)) {
        printf("Fallback to procedural terrain generation.\n");
    }
    gen_init();
}

void app_draw_world(Renderer *renderer, const WinWindow *window, const Player *player) {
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

void app_draw_sky(Renderer *renderer, const WinWindow *window) {
    int width, height;
    win_size(window, &width, &height);
    if (width <= 0 || height <= 0) { width = 1; height = 1; }
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);  glLoadIdentity();
    render_clear(renderer);
}

void app_frame_playing(GameApp *app, double frame_time) {
    double mouse_dx = 0.0, mouse_dy = 0.0;
    win_mouse_delta(&mouse_dx, &mouse_dy);
    phys_look(&app->player, (float)mouse_dx * PHYS_MOUSE_SENSITIVITY, -(float)mouse_dy * PHYS_MOUSE_SENSITIVITY);

    double delta = frame_time - app->last_time;
    app->last_time = frame_time;
    if (delta > MAX_FRAME_DELTA) delta = MAX_FRAME_DELTA;
    if (delta < 0.0) delta = 0.0;
    app->accumulator += delta;

    while (app->accumulator >= PHYSICS_STEP) {
        PlayerInput in;
        read_input(&in);
        phys_update(&app->player, &in, PHYSICS_STEP);
        app->accumulator -= PHYSICS_STEP;
        if (app->multiplayer_game) {
            float lx, ly, lz;
            phys_view_dir(&app->player, &lx, &ly, &lz);
            multiplayer_send_transform(&app->multiplayer, app->player.x, app->player.y, app->player.z, lx, ly, lz);
        }
    }

    if (app->multiplayer_game) {
        multiplayer_update(&app->multiplayer, frame_time);
        multiplayer_request_visible_players(&app->multiplayer, frame_time);
    }

    app_draw_world(&app->renderer, &app->window, &app->player);
    if (app->multiplayer_game) {
        int count = 0;
        const MultiplayerRemotePlayer *rem = multiplayer_remote_players(&app->multiplayer, &count);
        render_remote_players(rem, count);
    }

    if (win_escape_pressed()) {
        app->screen = SCREEN_PAUSE;
        win_mouse_capture(0);
        win_reset_input();
    }

    int w, h;
    win_size(&app->window, &w, &h);
    Ui hud;
    ui_frame_begin(&hud, app->font, w, h);
    fps_draw(&hud, &app->fps);
    ui_frame_end();
    win_swap(&app->window);
}
