#include <string.h>

#include "render/win_internal.h"

#define WIN_BUTTON_COUNT 8

void win_key_cb(GLFWwindow *window, int key, int scancode, int action, int mods);
void win_char_cb(GLFWwindow *window, unsigned int codepoint);
void win_reset_keys(void);
void win_clear_keys(void);

static int button_state[WIN_BUTTON_COUNT];
static int button_clicked[WIN_BUTTON_COUNT];
static double scroll_accum = 0.0;
static double mouse_dx = 0.0, mouse_dy = 0.0;
static double mouse_last_x = 0.0, mouse_last_y = 0.0;
static int mouse_tracking = 0, mouse_captured = 0;

static void mouse_button_cb(GLFWwindow *w, int button, int action, int mods) {
    (void)w; (void)mods;
    if (button >= 0 && button < WIN_BUTTON_COUNT) {
        button_state[button] = (action != GLFW_RELEASE);
        if (action == GLFW_PRESS) button_clicked[button] = 1;
    }
}

static void cursor_pos_cb(GLFWwindow *w, double x, double y) {
    (void)w;
    if (!mouse_captured) return;
    if (!mouse_tracking) { mouse_last_x = x; mouse_last_y = y; mouse_tracking = 1; return; }
    mouse_dx += x - mouse_last_x; mouse_dy += y - mouse_last_y;
    mouse_last_x = x; mouse_last_y = y;
}

static void focus_cb(GLFWwindow *w, int focused) {
    (void)w;
    if (!focused) { mouse_dx = mouse_dy = 0.0; mouse_tracking = 0; }
}

static void scroll_cb(GLFWwindow *w, double xo, double yo) { (void)w; (void)xo; scroll_accum += yo; }

void win_register_callbacks(GLFWwindow *window) {
    glfwSetKeyCallback(window, win_key_cb);
    glfwSetCharCallback(window, win_char_cb);
    glfwSetMouseButtonCallback(window, mouse_button_cb);
    glfwSetScrollCallback(window, scroll_cb);
    glfwSetCursorPosCallback(window, cursor_pos_cb);
    glfwSetWindowFocusCallback(window, focus_cb);
}

int win_button_down(int b) { return (b >= 0 && b < WIN_BUTTON_COUNT) ? button_state[b] : 0; }

void win_pointer_pixels(const WinWindow *w, int *x, int *y) {
    double sx = 0.0, sy = 0.0; int ww = 1, wh = 1, fw = 1, fh = 1;
    glfwGetCursorPos(w->window, &sx, &sy);
    glfwGetWindowSize(w->window, &ww, &wh);
    glfwGetFramebufferSize(w->window, &fw, &fh);
    if (x) *x = (int)(sx * ((ww > 0) ? (double)fw / ww : 1.0));
    if (y) *y = (int)(sy * ((wh > 0) ? (double)fh / wh : 1.0));
}

int win_mouse_clicked(int b) {
    if (b < 0 || b >= WIN_BUTTON_COUNT) return 0;
    const int c = button_clicked[b]; button_clicked[b] = 0; return c;
}

void win_mouse_capture(int capture) {
    capture = capture ? 1 : 0; mouse_dx = mouse_dy = 0.0;
    GLFWwindow *ctx = g_win_glfw_ready ? glfwGetCurrentContext() : NULL;
    if (!ctx) { mouse_captured = capture; return; }
    glfwSetInputMode(ctx, GLFW_CURSOR, capture ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    mouse_captured = capture; mouse_tracking = 0;
    if (!capture) {
        int ww = 1, wh = 1; glfwGetWindowSize(ctx, &ww, &wh);
        glfwSetCursorPos(ctx, (double)ww * 0.5, (double)wh * 0.5);
    }
}

int win_mouse_captured(void) { return mouse_captured; }
void win_mouse_delta(double *dx, double *dy) {
    if (dx) *dx = mouse_dx;
    if (dy) *dy = mouse_dy;
    mouse_dx = mouse_dy = 0.0;
}
double win_scroll_delta(void) { const double d = scroll_accum; scroll_accum = 0.0; return d; }

void win_reset_input(void) {
    memset(button_clicked, 0, sizeof button_clicked);
    scroll_accum = mouse_dx = mouse_dy = 0.0;
    mouse_tracking = 0;
    win_reset_keys();
}

void win_clear_state(void) {
    memset(button_state, 0, sizeof button_state);
    win_clear_keys();
    win_reset_input();
}
