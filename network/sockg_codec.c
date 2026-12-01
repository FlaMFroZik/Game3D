#include <stdio.h>
#include <string.h>

#include "network/sockg.h"

int sockg_split_endpoint(const char *endpoint, const char *default_port,
                         char *host, size_t host_size,
                         char *port, size_t port_size) {
    const char *port_start = default_port ? default_port : "";
    size_t host_length = 0;

    if (!endpoint || endpoint[0] == '\0' || port_start[0] == '\0') return 0;

    if (endpoint[0] == '[') {
        const char *closing = strchr(endpoint, ']');
        if (!closing || closing == endpoint + 1) return 0;
        host_length = (size_t)(closing - endpoint - 1);
        if (closing[1] != '\0') {
            if (closing[1] != ':' || closing[2] == '\0') return 0;
            port_start = closing + 2;
        }
        if (host_length >= host_size) return 0;
        memcpy(host, endpoint + 1, host_length);
    } else {
        const char *last_colon = strrchr(endpoint, ':');
        const char *first_colon = strchr(endpoint, ':');
        if (last_colon && last_colon == first_colon) {
            if (last_colon[1] == '\0') return 0;
            host_length = (size_t)(last_colon - endpoint);
            port_start = last_colon + 1;
        } else {
            host_length = strlen(endpoint);
        }
        if (host_length == 0 || host_length >= host_size) return 0;
        memcpy(host, endpoint, host_length);
    }

    if (strlen(port_start) >= port_size) return 0;
    host[host_length] = '\0';
    snprintf(port, port_size, "%s", port_start);
    return 1;
}

void sockg_write_u32_be(unsigned char *out, uint32_t value) {
    out[0] = (unsigned char)(value >> 24);
    out[1] = (unsigned char)(value >> 16);
    out[2] = (unsigned char)(value >> 8);
    out[3] = (unsigned char)value;
}

uint32_t sockg_read_u32_be(const unsigned char *in) {
    return ((uint32_t)in[0] << 24) |
           ((uint32_t)in[1] << 16) |
           ((uint32_t)in[2] << 8) |
           (uint32_t)in[3];
}

void sockg_write_f32_be(unsigned char *out, float value) {
    uint32_t bits = 0;
    memcpy(&bits, &value, sizeof bits);
    sockg_write_u32_be(out, bits);
}

float sockg_read_f32_be(const unsigned char *in) {
    const uint32_t bits = sockg_read_u32_be(in);
    float value = 0.0f;
    memcpy(&value, &bits, sizeof value);
    return value;
}
