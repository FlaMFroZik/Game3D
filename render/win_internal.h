#ifndef WIN_INTERNAL_H
#define WIN_INTERNAL_H

/* Внутренние состояния и колбэки ввода GLFW. */

#include "render/window.h"

extern int g_win_glfw_ready;

void win_register_callbacks(GLFWwindow *window);
void win_clear_state(void);

#endif /* WIN_INTERNAL_H */
