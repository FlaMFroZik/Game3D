#include <string.h>

#include "render/win_internal.h"

#define WIN_TEXT_QUEUE_SIZE 256

static int key_state[WIN_KEY_COUNT];
static int escape_pressed = 0;
static int text_events[WIN_TEXT_QUEUE_SIZE];
static int text_event_count = 0;

/* Вызывается и из win_mouse.c при сбросе событий. */
void win_reset_keys(void);
void win_clear_keys(void);

static void push_text_event(int event) {
    if (text_event_count < WIN_TEXT_QUEUE_SIZE) {
        text_events[text_event_count++] = event;
    }
}

static int key_slot(int key) {
    switch (key) {
        case GLFW_KEY_W: return WIN_KEY_W;
        case GLFW_KEY_A: return WIN_KEY_A;
        case GLFW_KEY_S: return WIN_KEY_S;
        case GLFW_KEY_D: return WIN_KEY_D;
        case GLFW_KEY_SPACE: return WIN_KEY_SPACE;
        case GLFW_KEY_LEFT_SHIFT:
        case GLFW_KEY_RIGHT_SHIFT: return WIN_KEY_SHIFT;
        default: return -1;
    }
}

void win_key_cb(GLFWwindow *window, int key, int scancode, int action, int mods) {
    (void)window; (void)scancode; (void)mods;
    const int slot = key_slot(key);
    if (slot >= 0) key_state[slot] = (action != GLFW_RELEASE);

    if (action == GLFW_PRESS && key == GLFW_KEY_ESCAPE) escape_pressed = 1;
    if ((action == GLFW_PRESS || action == GLFW_REPEAT) && key == GLFW_KEY_BACKSPACE)
        push_text_event(WIN_TEXT_BACKSPACE);
    if (action == GLFW_PRESS && (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER))
        push_text_event(WIN_TEXT_ENTER);
}

void win_char_cb(GLFWwindow *window, unsigned int codepoint) {
    (void)window;
    if (codepoint > 0 && codepoint <= 0x10ffffu) push_text_event((int)codepoint);
}

int win_key_down(WinKey key) {
    return (key >= 0 && key < WIN_KEY_COUNT) ? key_state[key] : 0;
}

int win_escape_pressed(void) {
    const int pressed = escape_pressed;
    escape_pressed = 0;
    return pressed;
}

int win_text_event(void) {
    if (text_event_count <= 0) return 0;
    const int event = text_events[0];
    if (--text_event_count > 0) {
        memmove(text_events, text_events + 1, (size_t)text_event_count * sizeof text_events[0]);
    }
    return event;
}

void win_reset_keys(void) {
    escape_pressed = 0;
    text_event_count = 0;
}

void win_clear_keys(void) {
    memset(key_state, 0, sizeof key_state);
    win_reset_keys();
}
