#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "model/emf.h"
#include "network/multiplayer.h"
#include "physics/physics.h"

#define MP_RETRY_SECONDS    0.75
#define MP_MAX_ATTEMPTS     5

#define MP_PACKET_INFO      1u
#define MP_PACKET_JOIN      2u
#define MP_PACKET_TRANSFORM 3u
#define MP_PACKET_PLAYERS   4u
#define MP_PACKET_LEAVE     5u
#define MP_PACKET_MODEL     6u

#define MP_MODEL_CHUNK      1024u
#define MP_MODEL_SIZE_MAX   (1024u * 1024u)
#define MP_MODEL_COUNT_MAX  16u

static void set_status(MultiplayerClient *client, const char *text) {
    snprintf(client->status, sizeof client->status, "%s", text);
}

static double sync_interval(void) {
    const double tps = client_tps();
    return (tps > 0.0) ? (1.0 / tps) : (1.0 / CLIENT_DEFAULT_TPS);
}

static void record_ptt(MultiplayerClient *c, double sent_at, double now) {
    if (sent_at <= 0.0 || now < sent_at) return;
    const double ms = (now - sent_at) * 1000.0;
    c->ptt_ms = (ms < CLIENT_MIN_PTT_MS) ? CLIENT_MIN_PTT_MS : ms;
    client_ping_push(c->ptt_ms);
}

static int send_packet(MultiplayerClient *client, const unsigned char *packet, size_t len) {
    if (!sockg_send(&client->socket, packet, len)) {
        set_status(client, "ОШИБКА ОТПРАВКИ UDP");
        return 0;
    }
    return 1;
}

static void send_simple_request(MultiplayerClient *c, unsigned char code, double now) {
    (void)send_packet(c, &code, 1);
    c->last_request_at = now;
    c->request_attempts++;
}

static int copy_cstr(char *out, size_t out_size, const unsigned char *pkt,
                     size_t len, size_t *off, int ascii_only) {
    const size_t start = *off;
    size_t end = start;
    while (end < len && pkt[end] != 0) {
        if (ascii_only && (pkt[end] < 0x20 || pkt[end] > 0x7e)) return 0;
        end++;
    }
    if (end == len || end - start >= out_size) return 0;
    memcpy(out, pkt + start, end - start);
    out[end - start] = '\0';
    *off = end + 1;
    return 1;
}

int multiplayer_parse_info(const unsigned char *pkt, size_t len, MultiplayerServerInfo *info) {
    size_t off = 7;
    if (!pkt || !info || len < off || pkt[0] != MP_PACKET_INFO ||
        !copy_cstr(info->name, sizeof info->name, pkt, len, &off, 0) ||
        !copy_cstr(info->map, sizeof info->map, pkt, len, &off, 1) ||
        off != len || pkt[2] > pkt[1]) {
        return 0;
    }
    info->max_players = pkt[1];
    info->players = pkt[2];
    info->tick = sockg_read_u32_be(pkt + 3);
    return 1;
}

static void receive_info(MultiplayerClient *c, const unsigned char *pkt, size_t len, double now) {
    MultiplayerServerInfo info;
    if (!multiplayer_parse_info(pkt, len, &info)) {
        set_status(c, "НЕВЕРНЫЙ ОТВЕТ [1] СЕРВЕРА");
        c->state = MULTIPLAYER_ERROR;
        return;
    }
    record_ptt(c, c->last_request_at, now);
    c->info = info;
    c->state = MULTIPLAYER_WAIT_JOIN;
    c->request_attempts = 0;
    set_status(c, "ЗАПРОС МЕСТА НА СЕРВЕРЕ");
    send_simple_request(c, MP_PACKET_JOIN, now);
}

static void receive_join(MultiplayerClient *c, const unsigned char *pkt, size_t len, double now) {
    if (len == 1) { c->state = MULTIPLAYER_FULL; set_status(c, "СЕРВЕР ПОЛОН"); return; }
    if (len != 5) { c->state = MULTIPLAYER_ERROR; set_status(c, "НЕВЕРНЫЙ ОТВЕТ [2] СЕРВЕРА"); return; }
    record_ptt(c, c->last_request_at, now);
    c->player_id = sockg_read_u32_be(pkt + 1);
    c->joined = 1;
    c->state = MULTIPLAYER_READY;
    c->last_send_at = c->last_recv_at = 0.0;
    set_status(c, "ПОДКЛЮЧЕНО ПО UDP");
}

static void receive_visible_players(MultiplayerClient *c, const unsigned char *pkt, size_t len, double now) {
    size_t off = 1;
    int count = 0;
    record_ptt(c, c->pending_players_at, now);
    c->pending_players_at = 0.0;
    while (off < len) {
        if (len - off < 24) { set_status(c, "НЕВЕРНЫЙ ОТВЕТ [4] СЕРВЕРА"); return; }
        if (count >= MULTIPLAYER_MAX_REMOTE_PLAYERS) break;
        MultiplayerRemotePlayer *p = &c->remote_players[count++];
        p->x = sockg_read_f32_be(pkt + off);      p->y = sockg_read_f32_be(pkt + off + 4);
        p->z = sockg_read_f32_be(pkt + off + 8);  p->look_x = sockg_read_f32_be(pkt + off + 12);
        p->look_y = sockg_read_f32_be(pkt + off + 16); p->look_z = sockg_read_f32_be(pkt + off + 20);
        off += 24;
        if (off == len) break;
        if (pkt[off++] != 0) { set_status(c, "НЕВЕРНЫЙ РАЗДЕЛИТЕЛЬ [4]"); return; }
    }
    c->remote_player_count = count;
    multiplayer_smooth_ingest(c, now);
}

static void reset_model_download(MultiplayerClient *c) {
    free(c->model_data);
    c->model_data = NULL;
    c->model_index = c->model_offset = c->model_size = 0;
    c->model_attempts = c->models_done = 0;
    c->next_model_request_at = 0.0;
}

static void save_model(MultiplayerClient *c) {
    char path[64];
    snprintf(path, sizeof path, "server-model-%u-%u.emf", (unsigned)c->player_id, (unsigned)c->model_index);
    FILE *file = fopen(path, "wbx");
    if (!file) { perror(path); return; }
    int ok = fwrite(c->model_data, 1, c->model_size, file) == c->model_size;
    if (fclose(file) != 0) ok = 0;

    EmfMesh mesh;
    if (ok && emf_load(path, &mesh)) { emf_free(&mesh); printf("Downloaded model: %s\n", path); }
    else { remove(path); fprintf(stderr, "Invalid or incomplete model: %s\n", path); }
}

static void receive_model(MultiplayerClient *c, const unsigned char *p, size_t n) {
    if (c->state != MULTIPLAYER_READY || c->models_done || !c->model_attempts || n < 17) return;
    if (sockg_read_u32_be(p + 1) != c->player_id ||
        sockg_read_u32_be(p + 5) != c->model_index ||
        sockg_read_u32_be(p + 9) != c->model_offset) return;

    const uint32_t size = sockg_read_u32_be(p + 13);
    if (size == 0 && n == 17 && c->model_offset == 0) { c->models_done = 1; return; }
    if (size > MP_MODEL_SIZE_MAX || size <= c->model_offset || (c->model_data && c->model_size != size)) return;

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
        free(c->model_data); c->model_data = NULL; c->model_offset = 0;
        if (++c->model_index == MP_MODEL_COUNT_MAX) c->models_done = 1;
    }
}

static void request_model_chunk(MultiplayerClient *c, double now) {
    if (c->models_done || now < c->next_model_request_at) return;
    if (c->model_attempts >= MP_MAX_ATTEMPTS) {
        free(c->model_data); c->model_data = NULL; c->models_done = 1;
        return;
    }
    unsigned char pkt[13] = {MP_PACKET_MODEL};
    sockg_write_u32_be(pkt + 1, c->player_id);
    sockg_write_u32_be(pkt + 5, c->model_index);
    sockg_write_u32_be(pkt + 9, c->model_offset);
    (void)send_packet(c, pkt, sizeof pkt);
    c->model_attempts++;
    c->next_model_request_at = now + MP_RETRY_SECONDS;
}

static void handle_packet(MultiplayerClient *c, const unsigned char *pkt, size_t len, double now) {
    if (len == 0) return;
    switch (pkt[0]) {
        case MP_PACKET_INFO:      if (c->state == MULTIPLAYER_WAIT_INFO) receive_info(c, pkt, len, now); break;
        case MP_PACKET_JOIN:      if (c->state == MULTIPLAYER_WAIT_JOIN) receive_join(c, pkt, len, now); break;
        case MP_PACKET_TRANSFORM: if (c->joined && len == 1) { record_ptt(c, c->pending_transform_at, now); c->pending_transform_at = 0.0; } break;
        case MP_PACKET_PLAYERS:   if (c->joined) receive_visible_players(c, pkt, len, now); break;
        case MP_PACKET_MODEL:     receive_model(c, pkt, len); break;
        default: break;
    }
}

void multiplayer_init(MultiplayerClient *c) {
    memset(c, 0, sizeof *c);
    sockg_init(&c->socket);
    c->state = MULTIPLAYER_IDLE;
    set_status(c, "НЕ ПОДКЛЮЧЕНО");
}

int multiplayer_connect(MultiplayerClient *c, const char *endpoint, double now) {
    multiplayer_disconnect(c);
    if (!endpoint || strlen(endpoint) > MULTIPLAYER_ENDPOINT_MAX) {
        c->state = MULTIPLAYER_ERROR; set_status(c, "НЕВЕРНЫЙ АДРЕС СЕРВЕРА"); return 0;
    }
    snprintf(c->endpoint, sizeof c->endpoint, "%s", endpoint);
    if (!sockg_open_connected(&c->socket, endpoint, MULTIPLAYER_DEFAULT_PORT, c->status, sizeof c->status)) {
        c->state = MULTIPLAYER_ERROR; return 0;
    }
    c->state = MULTIPLAYER_WAIT_INFO; c->request_attempts = 0;
    set_status(c, "ОЖИДАНИЕ ОТВЕТА СЕРВЕРА");
    send_simple_request(c, MP_PACKET_INFO, now);
    return 1;
}

void multiplayer_update(MultiplayerClient *c, double now) {
    unsigned char pkt[2048];
    size_t received = 0;
    if (!sockg_is_open(&c->socket)) return;

    for (;;) {
        const SockgResult res = sockg_recv(&c->socket, pkt, sizeof pkt, &received);
        if (res == SOCKG_EMPTY) break;
        if (res == SOCKG_ERROR) { set_status(c, "ОШИБКА ПРИЁМА UDP"); c->state = MULTIPLAYER_ERROR; break; }
        handle_packet(c, pkt, received, now);
    }

    if (c->state == MULTIPLAYER_READY) request_model_chunk(c, now);
    if (c->state != MULTIPLAYER_WAIT_INFO && c->state != MULTIPLAYER_WAIT_JOIN) return;
    if (now - c->last_request_at < MP_RETRY_SECONDS) return;
    if (c->request_attempts >= MP_MAX_ATTEMPTS) {
        c->state = MULTIPLAYER_TIMEOUT; set_status(c, "СЕРВЕР НЕ ОТВЕТИЛ"); return;
    }
    send_simple_request(c, (c->state == MULTIPLAYER_WAIT_INFO) ? MP_PACKET_INFO : MP_PACKET_JOIN, now);
}

void multiplayer_send_transform(MultiplayerClient *c, float x, float y, float z,
                                float lx, float ly, float lz, double now) {
    unsigned char pkt[29] = {MP_PACKET_TRANSFORM};
    if (!c->joined || !sockg_is_open(&c->socket)) return;
    if (c->last_send_at > 0.0 && now - c->last_send_at + 1e-9 < sync_interval()) return;
    sockg_write_u32_be(pkt + 1, c->player_id);
    sockg_write_f32_be(pkt + 5, x);   sockg_write_f32_be(pkt + 9, y);   sockg_write_f32_be(pkt + 13, z);
    sockg_write_f32_be(pkt + 17, lx); sockg_write_f32_be(pkt + 21, ly); sockg_write_f32_be(pkt + 25, lz);
    if (send_packet(c, pkt, sizeof pkt)) {
        c->last_send_at = now;
        if (c->pending_transform_at <= 0.0) c->pending_transform_at = now;
    }
}

void multiplayer_request_visible_players(MultiplayerClient *c, double now) {
    unsigned char pkt[5] = {MP_PACKET_PLAYERS};
    if (!c->joined || !sockg_is_open(&c->socket)) return;
    if (c->last_recv_at > 0.0 && now - c->last_recv_at + 1e-9 < sync_interval()) return;
    sockg_write_u32_be(pkt + 1, c->player_id);
    if (send_packet(c, pkt, sizeof pkt)) {
        c->last_recv_at = now;
        if (c->pending_players_at <= 0.0) c->pending_players_at = now;
    }
}

void multiplayer_disconnect(MultiplayerClient *c) {
    const unsigned char pkt[] = {MP_PACKET_LEAVE};
    if (c->joined && sockg_is_open(&c->socket)) (void)send_packet(c, pkt, sizeof pkt);
    sockg_close(&c->socket);
    reset_model_download(c);
    multiplayer_smooth_reset(c);
    c->joined = 0; c->player_id = 0; c->remote_player_count = 0;
    c->last_send_at = c->last_recv_at = 0.0;
    c->ptt_ms = c->pending_transform_at = c->pending_players_at = 0.0;
    memset(&c->info, 0, sizeof c->info);
    c->state = MULTIPLAYER_IDLE;
    set_status(c, "НЕ ПОДКЛЮЧЕНО");
}

int multiplayer_is_joined(const MultiplayerClient *c) { return c->joined; }
double multiplayer_ptt_ms(const MultiplayerClient *c) { return c->ptt_ms; }
const char *multiplayer_status(const MultiplayerClient *c) { return c->status; }
const MultiplayerServerInfo *multiplayer_server_info(const MultiplayerClient *c) { return &c->info; }
const MultiplayerRemotePlayer *multiplayer_remote_players(const MultiplayerClient *c, int *count) {
    if (count) *count = c->remote_player_count;
    return c->remote_players;
}
