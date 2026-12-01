#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "map/map_internal.h"

int map_tokenize(const char *line, char *storage, size_t storage_size,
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
            if (used + 1 >= storage_size) break;
            storage[used++] = c;
            p++;
        }
        storage[used++] = '\0';
    }
    return count;
}

int map_token_is_number(const char *token, float *out) {
    char *end = NULL;
    const float value = strtof(token, &end);
    if (end == token || *end != '\0' || !isfinite(value)) return 0;
    *out = value;
    return 1;
}

int map_parse_tile(const char *text, float *out) {
    float meters = 0.0f;
    if (!map_token_is_number(text, &meters) || meters < 0.0f) return 0;
    *out = meters;
    return 1;
}

const char *map_option_value(const char *token, const char *key) {
    const size_t len = strlen(key);
    if (strncmp(token, key, len) != 0 || token[len] != '=') return NULL;
    return token + len + 1;
}
