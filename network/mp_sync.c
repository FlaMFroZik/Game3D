#include "network/mp_internal.h"

void multiplayer_update(MultiplayerClient *client, double now) {
    unsigned char packet[2048];
    size_t received = 0;

    if (!sockg_is_open(&client->socket)) return;

    for (;;) {
        const SockgResult res = sockg_recv(&client->socket, packet, sizeof packet, &received);
        if (res == SOCKG_EMPTY) break;
        if (res == SOCKG_ERROR) {
            mp_set_status(client, "ОШИБКА ПРИЁМА UDP");
            client->state = MULTIPLAYER_ERROR;
            break;
        }
        mp_handle_packet(client, packet, received, now);
    }

    if (client->state == MULTIPLAYER_READY) {
        mp_model_request_chunk(client, now);
    }

    if (client->state != MULTIPLAYER_WAIT_INFO &&
        client->state != MULTIPLAYER_WAIT_JOIN) {
        return;
    }
    if (now - client->last_request_at < MP_RETRY_SECONDS) return;

    if (client->request_attempts >= MP_MAX_ATTEMPTS) {
        client->state = MULTIPLAYER_TIMEOUT;
        mp_set_status(client, "СЕРВЕР НЕ ОТВЕТИЛ");
        return;
    }

    if (client->state == MULTIPLAYER_WAIT_INFO) {
        mp_send_info_request(client, now);
    } else {
        mp_send_join_request(client, now);
    }
}

void multiplayer_send_transform(MultiplayerClient *client,
                                float x, float y, float z,
                                float look_x, float look_y, float look_z) {
    unsigned char packet[29];

    if (!client->joined || !sockg_is_open(&client->socket)) return;

    packet[0] = MP_PACKET_TRANSFORM;
    sockg_write_u32_be(packet + 1,  client->player_id);
    sockg_write_f32_be(packet + 5,  x);
    sockg_write_f32_be(packet + 9,  y);
    sockg_write_f32_be(packet + 13, z);
    sockg_write_f32_be(packet + 17, look_x);
    sockg_write_f32_be(packet + 21, look_y);
    sockg_write_f32_be(packet + 25, look_z);
    (void)mp_send_packet(client, packet, sizeof packet);
}

void multiplayer_request_visible_players(MultiplayerClient *client, double now) {
    unsigned char packet[5];

    if (!client->joined || !sockg_is_open(&client->socket) ||
        now < client->next_players_request_at) {
        return;
    }

    packet[0] = MP_PACKET_PLAYERS;
    sockg_write_u32_be(packet + 1, client->player_id);
    if (mp_send_packet(client, packet, sizeof packet)) {
        client->next_players_request_at = now + MP_PLAYERS_POLL_SECONDS;
    }
}
