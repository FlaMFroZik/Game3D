#ifndef _WIN32
#  define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "map/list.h"

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  define NOGDI
#  define NOUSER
#  define NOMINMAX
#  include <windows.h>
#else
#  include <dirent.h>
#  include <sys/stat.h>
#  include <sys/types.h>
#endif

static int is_map_file(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot || dot == name || strlen(dot) != 4) return 0;
    const char *ext = ".tfm";
    for (int i = 0; i < 4; i++) {
        char c = dot[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (c != ext[i]) return 0;
    }
    return 1;
}

static int list_dir(const char *dir, char names[][MAP_LIST_NAME_MAX], int max) {
    int count = 0;
#ifdef _WIN32
    char pattern[MAP_LIST_PATH_MAX];
    snprintf(pattern, sizeof pattern, "%s\\*", dir);
    WIN32_FIND_DATAA entry;
    HANDLE search = FindFirstFileA(pattern, &entry);
    if (search == INVALID_HANDLE_VALUE) return 0;
    do {
        const size_t len = strlen(entry.cFileName);
        if (count >= max) break;
        if (entry.cFileName[0] != '.' && !(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            && is_map_file(entry.cFileName) && len < MAP_LIST_NAME_MAX) {
            memcpy(names[count++], entry.cFileName, len + 1);
        }
    } while (FindNextFileA(search, &entry));
    FindClose(search);
#else
    DIR *d = opendir(dir);
    if (!d) return 0;
    struct dirent *entry;
    while (count < max && (entry = readdir(d)) != NULL) {
        const size_t len = strlen(entry->d_name);
        if (entry->d_name[0] == '.' || !is_map_file(entry->d_name) || len >= MAP_LIST_NAME_MAX) continue;
        char full[MAP_LIST_PATH_MAX];
        snprintf(full, sizeof full, "%s/%s", dir, entry->d_name);
        struct stat info;
        if (stat(full, &info) == 0 && S_ISREG(info.st_mode)) memcpy(names[count++], entry->d_name, len + 1);
    }
    closedir(d);
#endif
    return count;
}

static int compare_names(const void *a, const void *b) {
    return strcmp((const char *)a, (const char *)b);
}

int map_list_scan(MapList *list, const char *dir) {
    if (!list) return 0;
    snprintf(list->dir, sizeof list->dir, "%s", (dir && dir[0]) ? dir : ".");
    list->count = list_dir(list->dir, list->names, MAP_LIST_MAX);
    if (list->count > 1) qsort(list->names, (size_t)list->count, MAP_LIST_NAME_MAX, compare_names);
    return list->count;
}

void map_list_path(const MapList *list, int index, char *out, size_t out_size) {
    if (!out || out_size == 0) return;
    out[0] = '\0';
    if (!list || index < 0 || index >= list->count) return;
#ifdef _WIN32
    snprintf(out, out_size, "%s\\%s", list->dir, list->names[index]);
#else
    snprintf(out, out_size, "%s/%s", list->dir, list->names[index]);
#endif
}
