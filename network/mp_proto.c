#include <string.h>

#include "network/mp_internal.h"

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

int mp_parse_info_packet(const unsigned char *pkt, size_t len, MultiplayerServerInfo *info) {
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
    if (!mp_parse_info_packet(pkt, len, &info)) {
        mp_set_status(c, "НЕВЕРНЫЙ ОТВЕТ [1] СЕРВЕРА");
        c->state = MULTIPLAYER_ERROR;
        return;
    }
    c->info = info;
    c->state = MULTIPLAYER_WAIT_JOIN;
    c->request_attempts = 0;
    mp_set_status(c, "ЗАПРОС МЕСТА НА СЕРВЕРЕ");
    mp_send_join_request(c, now);
}

static void receive_join(MultiplayerClient *c, const unsigned char *pkt, size_t len) {
    if (len == 1) { c->state = MULTIPLAYER_FULL; mp_set_status(c, "СЕРВЕР ПОЛОН"); return; }
    if (len != 5) { c->state = MULTIPLAYER_ERROR; mp_set_status(c, "НЕВЕРНЫЙ ОТВЕТ [2] СЕРВЕРА"); return; }
    c->player_id = sockg_read_u32_be(pkt + 1);
    c->joined = 1;
    c->state = MULTIPLAYER_READY;
    c->next_players_request_at = 0.0;
    mp_set_status(c, "ПОДКЛЮЧЕНО ПО UDP");
}

static void receive_visible_players(MultiplayerClient *c, const unsigned char *pkt, size_t len) {
    size_t off = 1;
    int count = 0;
    while (off < len) {
        if (len - off < 24) { mp_set_status(c, "НЕВЕРНЫЙ ОТВЕТ [4] СЕРВЕРА"); return; }
        if (count >= MULTIPLAYER_MAX_REMOTE_PLAYERS) break;
        MultiplayerRemotePlayer *p = &c->remote_players[count++];
        p->x = sockg_read_f32_be(pkt + off);      p->y = sockg_read_f32_be(pkt + off + 4);
        p->z = sockg_read_f32_be(pkt + off + 8);  p->look_x = sockg_read_f32_be(pkt + off + 12);
        p->look_y = sockg_read_f32_be(pkt + off + 16); p->look_z = sockg_read_f32_be(pkt + off + 20);
        off += 24;
        if (off == len) break;
        if (pkt[off++] != 0) { mp_set_status(c, "НЕВЕРНЫЙ РАЗДЕЛИТЕЛЬ [4]"); return; }
    }
    c->remote_player_count = count;
}

void mp_handle_packet(MultiplayerClient *c, const unsigned char *pkt, size_t len, double now) {
    if (len == 0) return;
    switch (pkt[0]) {
        case MP_PACKET_INFO:    if (c->state == MULTIPLAYER_WAIT_INFO) receive_info(c, pkt, len, now); break;
        case MP_PACKET_JOIN:    if (c->state == MULTIPLAYER_WAIT_JOIN) receive_join(c, pkt, len); break;
        case MP_PACKET_MODEL:   mp_model_receive(c, pkt, len); break;
        case MP_PACKET_PLAYERS: if (c->joined) receive_visible_players(c, pkt, len); break;
        default: break;
    }
}
