#ifndef _WIN32
#  define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <string.h>

#include "map/list.h"

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  define NOGDI
#  define NOUSER
#  define NOMINMAX
#  include <windows.h>
#else
#  include <unistd.h>
#endif

static char game_dir[MAP_LIST_PATH_MAX];
static int game_dir_resolved = 0;

static void keep_directory(char *path) {
    const size_t len = strlen(path);
    for (size_t i = len; i > 0; i--) {
        if (path[i - 1] == '/' || path[i - 1] == '\\') {
            path[i - 1] = '\0';
            return;
        }
    }
    path[0] = '\0';
}

const char *map_list_game_dir(void) {
    if (game_dir_resolved) return game_dir;
    game_dir_resolved = 1;
    snprintf(game_dir, sizeof game_dir, ".");

    char path[MAP_LIST_PATH_MAX];
    size_t len = 0;

#ifdef _WIN32
    DWORD written = GetModuleFileNameA(NULL, path, (DWORD)sizeof path);
    if (written > 0 && written < sizeof path) {
        path[written] = '\0';
        len = written;
    }
#else
    ssize_t bytes = readlink("/proc/self/exe", path, sizeof path - 1);
    if (bytes > 0) {
        path[bytes] = '\0';
        len = (size_t)bytes;
    }
#endif

    if (len == 0) return game_dir;

    const int rooted = (path[0] == '/' || path[0] == '\\');
    keep_directory(path);

    if (path[0] != '\0') {
        snprintf(game_dir, sizeof game_dir, "%s", path);
    } else if (rooted) {
        snprintf(game_dir, sizeof game_dir, "/");
    }
    return game_dir;
}
