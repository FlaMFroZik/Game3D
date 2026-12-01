#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "model/emf.h"
#include "network/mp_internal.h"

void mp_model_reset(MultiplayerClient *client) {
    free(client->model_data);
    client->model_data = NULL;
    client->model_index = 0;
    client->model_offset = 0;
    client->model_size = 0;
    client->model_attempts = 0;
    client->models_done = 0;
    client->next_model_request_at = 0.0;
}

static void save_model(MultiplayerClient *client) {
    char path[64];
    snprintf(path, sizeof path, "server-model-%u-%u.emf",
             (unsigned)client->player_id, (unsigned)client->model_index);

    FILE *file = fopen(path, "wbx");
    if (!file) { perror(path); return; }

    int ok = fwrite(client->model_data, 1, client->model_size, file) == client->model_size;
    if (fclose(file) != 0) ok = 0;

    EmfMesh mesh;
    if (ok && emf_load(path, &mesh)) {
        emf_free(&mesh);
        printf("Downloaded model: %s\n", path);
    } else {
        remove(path);
        fprintf(stderr, "Invalid or incomplete model: %s\n", path);
    }
}

void mp_model_receive(MultiplayerClient *c, const unsigned char *p, size_t n) {
    if (c->state != MULTIPLAYER_READY || c->models_done || !c->model_attempts || n < 17) return;
    if (sockg_read_u32_be(p + 1) != c->player_id ||
        sockg_read_u32_be(p + 5) != c->model_index ||
        sockg_read_u32_be(p + 9) != c->model_offset) return;

    const uint32_t size = sockg_read_u32_be(p + 13);
    if (size == 0 && n == 17 && c->model_offset == 0) { c->models_done = 1; return; }
    if (size > MP_MODEL_SIZE_MAX || size <= c->model_offset ||
        (c->model_data && c->model_size != size)) return;

    uint32_t chunk = size - c->model_offset;
    if (chunk > MP_MODEL_CHUNK) chunk = MP_MODEL_CHUNK;
    if (n != 17 + chunk) return;

    if (!c->model_data) {
        c->model_data = malloc(size);
        if (!c->model_data) { c->models_done = 1; return; }
        c->model_size = size;
    }

    memcpy(c->model_data + c->model_offset, p + 17, chunk);
    c->model_offset += chunk;
    c->model_attempts = 0;
    c->next_model_request_at = 0.0;

    if (c->model_offset == size) {
        save_model(c);
        free(c->model_data);
        c->model_data = NULL;
        c->model_offset = 0;
        if (++c->model_index == MP_MODEL_COUNT_MAX) c->models_done = 1;
    }
}

void mp_model_request_chunk(MultiplayerClient *c, double now) {
    if (c->models_done || now < c->next_model_request_at) return;
    if (c->model_attempts >= MP_MAX_ATTEMPTS) {
        free(c->model_data);
        c->model_data = NULL;
        c->models_done = 1;
        return;
    }

    unsigned char packet[13] = {MP_PACKET_MODEL};
    sockg_write_u32_be(packet + 1, c->player_id);
    sockg_write_u32_be(packet + 5, c->model_index);
    sockg_write_u32_be(packet + 9, c->model_offset);
    (void)mp_send_packet(c, packet, sizeof packet);
    c->model_attempts++;
    c->next_model_request_at = now + MP_RETRY_SECONDS;
}
