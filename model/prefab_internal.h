#ifndef PREFAB_INTERNAL_H
#define PREFAB_INTERNAL_H

/* Внутренние функции реестра и поиска префабов. */

#include <stddef.h>

#include "model/prefab.h"
#include "render/texpool.h"

extern TexPool g_prefab_textures;

int prefab_same_name(const char *a, const char *b);
int prefab_copy_text(char *out, size_t size, const char *text);

void prefab_add_name(const char *name, Prefab *prefab);
void prefab_add_entry(Prefab *prefab);
Prefab *prefab_find_by_file(const char *path);

int prefab_find_file(const char *name, const char *base_dir,
                     char *out, size_t size);
int prefab_probe_file(const char *dir, const char *rel, char *out, size_t size);
int prefab_path_is_absolute(const char *path);
void prefab_directory_of(const char *path, char *out, size_t size);
void prefab_base_name(const char *path, char *out, size_t size);

Prefab *prefab_load_file(const char *path, const char *requested);

#endif /* PREFAB_INTERNAL_H */
