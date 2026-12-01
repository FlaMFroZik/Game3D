#include <stdio.h>
#include <string.h>

#include "render/win_internal.h"

int g_win_glfw_ready = 0;

static const char *glfw_error_string(void) {
    const char *description = NULL;
    glfwGetError(&description);
    return description ? description : "unknown error";
}

static void set_base_hints(void) {
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
}

int win_init(WinWindow *w, int width, int height, const char *title) {
    memset(w, 0, sizeof(*w));
    win_clear_state();
    g_win_glfw_ready = 0;

    if (!glfwInit()) {
        fprintf(stderr, "Cannot initialize GLFW: %s\n", glfw_error_string());
        return 0;
    }
    g_win_glfw_ready = 1;

    set_base_hints();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_COMPAT_PROFILE);
    w->window = glfwCreateWindow(width, height, title, NULL, NULL);

    if (!w->window) {
        glfwDefaultWindowHints();
        set_base_hints();
        w->window = glfwCreateWindow(width, height, title, NULL, NULL);
        if (!w->window) {
            fprintf(stderr, "Cannot create window: %s\n", glfw_error_string());
            win_shutdown(w);
            return 0;
        }
    }

    glfwMakeContextCurrent(w->window);
    glfwSetWindowSizeLimits(w->window, 320, 240, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwSwapInterval(1);
    win_register_callbacks(w->window);
    return 1;
}

void win_shutdown(WinWindow *w) {
    if (w->window) {
        if (win_mouse_captured()) win_mouse_capture(0);
        glfwDestroyWindow(w->window);
        w->window = NULL;
    }
    if (g_win_glfw_ready) {
        glfwTerminate();
        g_win_glfw_ready = 0;
    }
}

int win_poll(WinWindow *w) {
    glfwPollEvents();
    return w->window && glfwWindowShouldClose(w->window);
}

double win_time_seconds(void) { return glfwGetTime(); }
void win_size(const WinWindow *w, int *width, int *height) { glfwGetFramebufferSize(w->window, width, height); }
void win_swap(const WinWindow *w) { glfwSwapBuffers(w->window); }
