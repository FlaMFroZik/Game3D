/* readlink виден при строгом -std=c11 только после feature test macro. */
#ifndef _WIN32
#  define _POSIX_C_SOURCE 200809L
#endif

#include "map/map.h"

#include "log.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#  include <unistd.h>
#endif

/* Каталог исполняемого файла сервера — как каталог игры у клиента. */
static const char *map_exe_dir(void) {
    static char exe_dir[SRV_MODEL_PATH_MAX + 1] = {0};
    static int resolved = 0;
    if (resolved) return exe_dir;
    resolved = 1;

#ifndef _WIN32
    {
        ssize_t len = readlink("/proc/self/exe", exe_dir, sizeof(exe_dir) - 1);
        if (len <= 0) {
            snprintf(exe_dir, sizeof exe_dir, ".");
        } else {
            exe_dir[len] = '\0';
            char *slash = strrchr(exe_dir, '/');
            if (slash != NULL) *slash = '\0';
            else {
                snprintf(exe_dir, sizeof exe_dir, ".");
            }
        }
    }
#else
    snprintf(exe_dir, sizeof exe_dir, ".");
#endif
    return exe_dir;
}

/* ---------- Валидация .emf (как у клиента, model/emf.c) ----------
 *
 * Проверяются: magic "emf", версия 4 (заголовок 144 байта) или 3
 * (80 байт), числа вершин и индексов (не нулевые, в разумных пределах,
 * индексы кратны трём), размер файла (не меньше объявленного
 * заголовка и тела) и что каждый индекс указывает на вершину.
 * Сервер не грузит меш — ему нужен только список файлов для [6]. */
#define SRV_EMF_NAME_MAX   64u
#define SRV_EMF_HEADER_V4  144u
#define SRV_EMF_HEADER_V3  80u
#define SRV_EMF_MAX_POINTS  4000000u
#define SRV_EMF_MAX_INDICES 12000000u

static uint32_t em_u32_le(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int emf_validate_file(const char *path) {
    FILE *file = fopen(path, "rb");
    unsigned char magic[4];
    unsigned char version8[4];
    uint32_t version;
    uint32_t num_points = 0;
    uint32_t num_indices = 0;
    uint32_t header_size;
    long file_size;
    size_t expected;
    int ok;

    if (file == NULL) return 0;

    ok = fread(magic, 1, 4, file) == 4
       && fread(version8, 1, 4, file) == 4;
    if (!ok) { fclose(file); return 0; }
    /* Клиент читает magic как 4 байта "emf\0". */
    if (memcmp(magic, "emf\0", 4) != 0) {
        fclose(file);
        return 0;
    }
    version = em_u32_le(version8);

    if (version == 4) {
        unsigned char rest[64 + 64 + 4 + 4];
        header_size = SRV_EMF_HEADER_V4;
        if (fread(rest, 1, sizeof rest, file) != sizeof rest) {
            fclose(file); return 0;
        }
        num_points = em_u32_le(rest + 64 + 64);
        num_indices = em_u32_le(rest + 64 + 64 + 4);
    } else if (version == 3) {
        unsigned char rest[4 + 4 + 64];
        header_size = SRV_EMF_HEADER_V3;
        if (fread(rest, 1, sizeof rest, file) != sizeof rest) {
            fclose(file); return 0;
        }
        num_points = em_u32_le(rest);
        num_indices = em_u32_le(rest + 4);
    } else {
        fclose(file); return 0;
    }

    if (num_points == 0 || num_indices == 0 ||
        num_points > SRV_EMF_MAX_POINTS || num_indices > SRV_EMF_MAX_INDICES ||
        num_indices % 3u != 0u) {
        fclose(file); return 0;
    }

    expected = (size_t)header_size
             + (size_t)num_points * 3u * 4u
             + (size_t)num_points * 2u * 4u
             + (size_t)num_indices * 4u;

    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return 0; }
    file_size = ftell(file);
    if (file_size < 0 || (size_t)file_size < expected) {
        fclose(file); return 0;
    }

    /* Последний шаг клиента: каждый индекс указывает на вершину. */
    const size_t point_bytes = (size_t)num_points * 5u * 4u;
    long indices_offset = (long)header_size + (long)point_bytes;
    if (fseek(file, indices_offset, SEEK_SET) != 0) { fclose(file); return 0; }
    unsigned char *idx_buf = malloc((size_t)num_indices * 4u);
    if (idx_buf == NULL) { fclose(file); return 0; }
    ok = fread(idx_buf, 4, num_indices, file) == num_indices;
    if (ok) {
        for (uint32_t i = 0; i < num_indices; i++) {
            if (em_u32_le(idx_buf + (size_t)i * 4u) >= num_points) {
                ok = 0;
                break;
            }
        }
    }
    free(idx_buf);
    fclose(file);
    return ok;
}

#include "protocol.h"

/* Те же пределы, что у клиента: строка — 512 байт, токен — не длиннее
 * 256 байт. Слишком длинная строка/токен у клиента обрезается и
 * продолжает парситься, у сервера — строка пропускается с записью
 * в лог, чтобы не собрать геометрию из обрезанного файла. */
#define SRV_MAP_LINE_MAX  512
#define SRV_MAP_MAX_TOKENS 32
#define SRV_MAP_TOKEN_MAX 256
/* Верхний предел кубов: защита от злонамеренно огромного файла.
 * Ручные карты на порядки меньше. */
#define SRV_MAP_MAX_CUBES ((size_t)1 << 20)

/* Разбор числа: токен должен быть числом целиком и быть конечным
 * (nan/inf клиент не принимает — так же и здесь). */
static int map_token_is_number(const char *token, float *out) {
    char *end = NULL;
    float value;

    if (token == NULL || *token == '\0') return 0;
    value = strtof(token, &end);
    if (end == token || *end != '\0') return 0;
    if (!isfinite(value)) return 0;
    *out = value;
    return 1;
}

static int map_append_box(SrvMap *map, float x, float y, float z,
                          float sx, float sy, float sz) {
    SrvBox *box;

    if (map->count >= SRV_MAP_MAX_CUBES) return 0;

    if (map->count == map->capacity) {
        const size_t new_capacity = map->capacity > 0 ? map->capacity * 2 : 64;
        SrvBox *grown = realloc(map->boxes, new_capacity * sizeof *grown);
        if (grown == NULL) return 0;
        map->boxes = grown;
        map->capacity = new_capacity;
    }

    box = &map->boxes[map->count++];
    /* Отрицательные размеры переворачивают куб — приводим к min/max. */
    box->min_x = x < x + sx ? x : x + sx;
    box->max_x = x < x + sx ? x + sx : x;
    box->min_y = y < y + sy ? y : y + sy;
    box->max_y = y < y + sy ? y + sy : y;
    box->min_z = z < z + sz ? z : z + sz;
    box->max_z = z < z + sz ? z + sz : z;
    return 1;
}

/* ---------- Каталог моделей ----------
 *
 * SrvModelRefs — временные ссылки на модели, собранные при разборе
 * строк карты. После прохождения файла refs резолвятся в SrvModelFile
 * (путь к .emf + размер файла), в порядке первого упоминания, без
 * повторов файлов — как реестр префабов клиента. */
typedef struct {
    char name[SRV_MODEL_NAME_MAX + 1];
} SrvModelRef;

typedef struct {
    SrvModelRef *refs;
    size_t count;
    size_t capacity;
} SrvModelRefs;

/* Сравнение строк без учёта регистра, как клиента (same_name). */
static int map_same_name(const char *a, const char *b) {
    for (;; a++, b++) {
        char x = *a;
        char y = *b;
        if (x >= 'A' && x <= 'Z') x = (char)(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = (char)(y - 'A' + 'a');
        if (x != y) return 0;
        if (x == '\0') return 1;
    }
}

static int map_model_ref_add(SrvModelRefs *refs, const char *name) {
    size_t i;

    for (i = 0; i < refs->count; i++) {
        if (map_same_name(refs->refs[i].name, name)) return 1;
    }

    if (refs->count == refs->capacity) {
        const size_t new_capacity = refs->capacity > 0 ? refs->capacity * 2 : 8;
        const size_t total = new_capacity * sizeof(*refs->refs);
        SrvModelRef *grown = realloc(refs->refs, total);
        if (grown == NULL) return 0;
        refs->refs = grown;
        refs->capacity = new_capacity;
    }
    snprintf(refs->refs[refs->count].name,
             sizeof refs->refs[refs->count].name, "%s", name);
    refs->count++;
    return 1;
}

static void map_model_refs_free(SrvModelRefs *refs) {
    free(refs->refs);
    refs->refs = NULL;
    refs->count = 0;
    refs->capacity = 0;
}

/* ---------- Токенизатор (как у клиента) ----------
 *
 * Разделители — пробелы и табы; кавычки ("..." или '...') склеивают
 * пробелы внутрь токена (кавычки в токен не попадают); '#' в начале
 * токена начинает комментарий до конца строки. # внутри токена —
 * обычный символ. Возвращает число токенов; *overflow — строка была
 * длиннее буфера или токенов больше, чем вместится. */
static int map_tokenize(const char *line, char *storage, size_t storage_size,
                        char *tokens[], int max_tokens, int *overflow) {
    int count = 0;
    size_t used = 0;
    const char *p = line;

    if (overflow) *overflow = 0;

    while (*p != '\0') {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p == '\0' || *p == '#') break;

        if (count == max_tokens || used + 1 >= storage_size) {
            if (overflow) *overflow = 1;
            break;
        }

        tokens[count++] = storage + used;

        char quote = '\0';
        while (*p != '\0') {
            const char c = *p;
            if (quote != '\0') {
                if (c == quote) { quote = '\0'; p++; continue; }
            } else if (c == '"' || c == '\'') {
                quote = c; p++; continue;
            } else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                break;
            }

            if (used + 1 >= storage_size) break;   /* строка длиннее буфера */
            storage[used++] = c;
            p++;
        }
        storage[used++] = '\0';
    }
    return count;
}

static int map_is_directive(const char *key) {
    return strcmp(key, "texture") == 0 || strcmp(key, "tex") == 0
        || strcmp(key, "tile") == 0
        || strcmp(key, "repeat") == 0 || strcmp(key, "stretch") == 0;
}

/* ---------- Разбор строки ----------
 * Формат клиента Game3D:
 *   <префаб> x y z sx sy sz [опции]   — новая карта
 *   x y z sx sy sz [опции]             — старая карта (объект куба)
 * Директивы (texture/tex/tile/repeat/stretch) на геометрию не влияют
 * и пропускаются; комментарии и пустые строки пропускаются. */
static int map_parse_line(char *line, int line_number, SrvMap *map,
                          SrvModelRefs *refs) {
    char storage[SRV_MAP_MAX_TOKENS * SRV_MAP_TOKEN_MAX];
    char *tokens[SRV_MAP_MAX_TOKENS];
    int overflow = 0;
    int count;
    int i;
    float v[6];

    count = map_tokenize(line, storage, sizeof(storage), tokens,
                         SRV_MAP_MAX_TOKENS, &overflow);
    if (overflow) {
        srv_log(SRV_LOG_ERROR, "карта: строка %d: слишком много токенов или "
                "слишком длинная строка — строка пропущена", line_number);
        return -1;
    }
    if (count == 0) return 0;

    /* Директивы внешнего вида действуют на отрисовку у клиента, геометрии
     * не касаются. */
    if (map_is_directive(tokens[0])) return 0;

    float legacy;
    int numbers_start;   /* индекс первого числа */
    int is_cube = 0;

    if (map_token_is_number(tokens[0], &legacy)) {
        /* Старая карта: строка начинается сразу с координат. Читаем её
         * как встроенный куб, как клиент. */
        numbers_start = 0;
        is_cube = 1;
    } else {
        /* Новая карта: первый токен — имя префаба (куб или модель).
         * Серверу не нужно знать префаб — ему нужен AABB объекта. */
        numbers_start = 1;
        is_cube = map_same_name(tokens[0], "cube");
    }

    if (count - numbers_start < 6) {
        srv_log(SRV_LOG_ERROR, "карта: строка %d: нужно «x y z sx sy sz», "
                "чисел всего %d — строка пропущена",
                line_number, count - numbers_start);
        return -1;
    }
    for (i = 0; i < 6; i++) {
        if (!map_token_is_number(tokens[numbers_start + i], &v[i])) {
            srv_log(SRV_LOG_ERROR, "карта: строка %d: «%s» — не число, "
                    "строка пропущена", line_number,
                    tokens[numbers_start + i]);
            return -1;
        }
    }

    if (!map_append_box(map, v[0], v[1], v[2], v[3], v[4], v[5])) {
        return -2;
    }

    if (!is_cube) {
        /* Модель: запомнить имя префаба — для каталога моделей .tfm. */
        if (!map_model_ref_add(refs, tokens[0])) {
            srv_log(SRV_LOG_ERROR, "карта: строка %d: не хватило памяти "
                    "для каталога моделей", line_number);
            return -2;
        }
    }
    return 1;
}

/* ---------- Резолв моделей (как у клиента) ----------
 *
 * Как в model/prefab.c: имя префаба либо абсолютный путь, либо
 * путь с разделителем/'.emf' (ищется рядом с картой, затем в
 * текущем каталоге), либо имя модели (ищется в подкаталогах "",
 * "models" и "assets/models" рядом с картой, затем в текущем
 * каталоге). Серверу не нужен каталог игры клиента — чаще всего
 * он запускается там, где лежат карта и модели. */
static int map_file_readable(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    fclose(f);
    return 1;
}

static int map_path_is_absolute(const char *path) {
    if (path[0] == '/' || path[0] == '\\') return 1;
    if (path[0] >= 'A' && path[0] <= 'Z' && path[1] == ':') return 1;
    if (path[0] >= 'a' && path[0] <= 'z' && path[1] == ':') return 1;
    return 0;
}

static int map_has_separator(const char *name) {
    return strchr(name, '/') != NULL || strchr(name, '\\') != NULL;
}

static int map_has_emf_extension(const char *name) {
    const size_t len = strlen(name);
    return len > 4 && map_same_name(name + len - 4, ".emf");
}

/* Пробует dir/rel (dir может быть пустым) и копирует путь в out. */
static int map_probe(const char *dir, const char *rel, char *out, size_t size) {
    char path[SRV_MODEL_PATH_MAX + 1];

    if (dir != NULL && dir[0] != '\0') {
        const size_t len = strlen(dir);
        const char *sep = (dir[len - 1] == '/' || dir[len - 1] == '\\') ? "" : "/";
        const int written = snprintf(path, sizeof path, "%s%s%s", dir, sep, rel);
        if (written < 0 || (size_t)written >= sizeof path) return 0;
    } else {
        const int written = snprintf(path, sizeof path, "%s", rel);
        if (written < 0 || (size_t)written >= sizeof path) return 0;
    }

    if (!map_file_readable(path)) return 0;
    snprintf(out, size, "%s", path);
    return 1;
}

/* Каталог файла вместе с завершающим разделителем: "" — файл без каталога. */
static void map_directory_of(const char *path, char *out, size_t size) {
    const char *slash = strrchr(path, '/');
    const char *backslash = strrchr(path, '\\');
    const char *last;

    out[0] = '\0';
    if (slash == NULL && backslash == NULL) return;
    last = (backslash != NULL && (slash == NULL || backslash > slash))
        ? backslash : slash;

    size_t len = (size_t)(last - path) + 1;
    if (len >= size) len = size - 1;
    memcpy(out, path, len);
    out[len] = '\0';
}

/* Файл .emf по имени префаба из карты. Порядок поиска — как у клиента
 * (model/prefab.c): либо рядом с картой, либо в текущем каталоге или
 * в каталоге исполняемого файла сервера; при путём — только карта и
 * текущий каталог. */
static int map_find_model_emf(const char *name, const char *base_dir,
                              char *out, size_t size) {
    static const char *const subdirs[] = { "", "models", "assets/models" };
    const char *game_dir = map_exe_dir();
    size_t i;

    if (name == NULL || name[0] == '\0') return 0;

    if (map_path_is_absolute(name)) return map_probe("", name, out, size);

    if (map_has_separator(name) || map_has_emf_extension(name)) {
        return map_probe(base_dir, name, out, size)
            || map_probe("", name, out, size);
    }

    for (i = 0; i < sizeof subdirs / sizeof subdirs[0]; i++) {
        char file[SRV_MODEL_PATH_MAX + 1];
        int written;

        if (subdirs[i][0] != '\0') {
            written = snprintf(file, sizeof file, "%s/%s.emf",
                               subdirs[i], name);
        } else {
            written = snprintf(file, sizeof file, "%s.emf", name);
        }
        if (written < 0 || (size_t)written >= sizeof file) continue;

        if (map_probe(base_dir, file, out, size)) return 1;
        if (map_probe("", file, out, size)) return 1;
        if (map_probe(game_dir, file, out, size)) return 1;
    }
    return 0;
}

/* Добавляет модель в каталог. Один файл — одна запись, первый случай
 * выигрывает (как клиент переиспользует загруженную модель). */
static int map_models_append(SrvMap *map, const char *name, const char *path) {
    size_t i;

    for (i = 0; i < map->models.count; i++) {
        if (strcmp(map->models.files[i].path, path) == 0) return 1;
    }

    if (map->models.count >= map->models.capacity) {
        const size_t new_capacity = map->models.capacity > 0
            ? map->models.capacity * 2 : 8;
        SrvModelFile *grown = realloc(map->models.files,
                                      new_capacity * sizeof(*grown));
        if (grown == NULL) return 0;
        map->models.files = grown;
        map->models.capacity = new_capacity;
    }

    snprintf(map->models.files[map->models.count].name,
             sizeof map->models.files[map->models.count].name, "%s", name);
    snprintf(map->models.files[map->models.count].path,
             sizeof map->models.files[map->models.count].path, "%s", path);
    map->models.count++;
    return 1;
}

/* Размер файла в байтах; 0 — файл недоступен. */
static int map_file_size(const char *path) {
    FILE *file = fopen(path, "rb");
    long size;

    if (file == NULL) return -1;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return -1; }
    size = ftell(file);
    fclose(file);
    if (size < 0) return -1;
    return (int)size;
}

/* Резолвит временные refs в каталог SrvModels: путь и размер файла.
 * Текущий контракт [6] допускает не больше 16 моделей в каталоге —
 * лишние карточные модели в каталог не попадают (клиент их и так
 * не запрашивает), ошибка логируется. */
#define SRV_MAP_MAX_MODELS 16u

static void map_models_fill(SrvMap *map, SrvModelRefs *refs,
                            const char *map_path) {
    char base_dir[SRV_MODEL_PATH_MAX + 1];
    size_t i;

    map_directory_of(map_path, base_dir, sizeof base_dir);

    for (i = 0; i < refs->count; i++) {
        char path[SRV_MODEL_PATH_MAX + 1];
        int size;

        if (!map_find_model_emf(refs->refs[i].name, base_dir, path,
                                sizeof path)) {
            srv_log(SRV_LOG_ERROR, "карта: модель «%s» не найдена (ищется "
                    "рядом с картой, в текущем каталоге и каталоге "
                    "исполняемого файла) — не отдаётся клиентам",
                    refs->refs[i].name);
            continue;
        }

        size = map_file_size(path);
        if (size <= 0) {
            srv_log(SRV_LOG_ERROR, "карта: модель «%s» («%s»): файл пуст или "
                    "недоступен — не отдаётся клиентам", refs->refs[i].name,
                    path);
            continue;
        }
        if (size > (int)SRV_MODEL_FILE_MAX) {
            srv_log(SRV_LOG_ERROR, "карта: модель «%s» («%s»): файл больше "
                    "1 МБ — не отдаётся клиентам", refs->refs[i].name, path);
            continue;
        }

        /* Проверки файла — как у клиента (magic, версия 4 или 3,
         * счётчики, размер, индексы); битый .emf не отдаётся. */
        if (!emf_validate_file(path)) {
            srv_log(SRV_LOG_ERROR, "карта: модель «%s» («%s»): не читается как "
                    ".emf (магическое число, версия, счётчики, размер или "
                    "индексы) — не отдаётся клиентам", refs->refs[i].name,
                    path);
            continue;
        }

        if (map->models.count >= SRV_MAP_MAX_MODELS) {
            srv_log(SRV_LOG_ERROR, "карта: не больше 16 моделей в каталоге "
                    "[6]; модель «%s» не добавлена", refs->refs[i].name);
            continue;
        }

        if (!map_models_append(map, refs->refs[i].name, path)) {
            srv_log(SRV_LOG_ERROR, "карта: не хватило памяти для каталога "
                    "моделей");
            return;
        }
    }
}

int srv_map_load(SrvMap *map, const char *path) {
    FILE *file;
    char line[SRV_MAP_LINE_MAX];
    int line_number = 0;
    int cubes = 0;
    int errors = 0;
    int overflow = 0;
    SrvModelRefs refs = {NULL, 0, 0};

    map->boxes = NULL;
    map->count = 0;
    map->capacity = 0;
    map->models.files = NULL;
    map->models.count = 0;
    map->models.capacity = 0;

    file = fopen(path, "r");
    if (file == NULL) {
        srv_log(SRV_LOG_ERROR, "не удалось открыть карту «%s»", path);
        return 0;
    }

    while (fgets(line, sizeof line, file) != NULL) {
        int result;

        line[strcspn(line, "\r\n")] = '\0';
        line_number++;

        result = map_parse_line(line, line_number, map, &refs);
        if (result == 1) {
            cubes++;
        } else if (result == -1) {
            errors++;
        } else if (result == -2) {
            overflow = 1;
            break;
        }
    }
    fclose(file);

    if (overflow) {
        srv_log(SRV_LOG_ERROR, "карта «%s»: слишком много кубов или не "
                "хватило памяти (загружено %zu)", path, map->count);
        srv_map_free(map);
        map_model_refs_free(&refs);
        return 0;
    }

    map_models_fill(map, &refs, path);
    map_model_refs_free(&refs);

    srv_log(SRV_LOG_INFO, "карта «%s»: %d куб(ов)%s, %zu модель(ей)",
            path, cubes,
            errors > 0 ? ", некорректные строки пропущены" : "",
            map->models.count);
    return 1;
}

void srv_map_free(SrvMap *map) {
    free(map->boxes);
    free(map->models.files);
    map->boxes = NULL;
    map->count = 0;
    map->capacity = 0;
    map->models.files = NULL;
    map->models.count = 0;
    map->models.capacity = 0;
}

size_t srv_map_model_read(const SrvMap *map, uint32_t index, uint32_t offset,
                          unsigned char *out, size_t capacity,
                          uint32_t *size_out) {
    FILE *file;
    long file_size;
    size_t read;

    if (size_out != NULL) *size_out = 0;
    if (map == NULL || index >= map->models.count) return 0;
    if (capacity == 0) return 0;
    if (out == NULL) return 0;

    file = fopen(map->models.files[index].path, "rb");
    if (file == NULL) return 0;

    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return 0; }
    file_size = ftell(file);
    if (file_size < 0) { fclose(file); return 0; }
    if (size_out != NULL) *size_out = (uint32_t)file_size;

    if ((uint64_t)offset >= (uint64_t)file_size) { fclose(file); return 0; }
    if (fseek(file, (long)offset, SEEK_SET) != 0) { fclose(file); return 0; }

    size_t chunk = (size_t)(file_size - (long)offset);
    if (chunk > capacity) chunk = capacity;

    read = fread(out, 1, chunk, file);
    fclose(file);
    return read;
}
