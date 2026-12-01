#include <stdio.h>
#include <string.h>

#include "network/mp_internal.h"

void mp_set_status(MultiplayerClient *client, const char *text) {
    snprintf(client->status, sizeof client->status, "%s", text);
}

int mp_send_packet(MultiplayerClient *client, const unsigned char *packet, size_t len) {
    if (!sockg_send(&client->socket, packet, len)) {
        mp_set_status(client, "ОШИБКА ОТПРАВКИ UDP");
        return 0;
    }
    return 1;
}

void mp_send_info_request(MultiplayerClient *client, double now) {
    const unsigned char packet[] = {MP_PACKET_INFO};
    (void)mp_send_packet(client, packet, sizeof packet);
    client->last_request_at = now;
    client->request_attempts++;
}

void mp_send_join_request(MultiplayerClient *client, double now) {
    const unsigned char packet[] = {MP_PACKET_JOIN};
    (void)mp_send_packet(client, packet, sizeof packet);
    client->last_request_at = now;
    client->request_attempts++;
}

void multiplayer_init(MultiplayerClient *client) {
    memset(client, 0, sizeof *client);
    sockg_init(&client->socket);
    client->state = MULTIPLAYER_IDLE;
    mp_set_status(client, "НЕ ПОДКЛЮЧЕНО");
}

int multiplayer_connect(MultiplayerClient *client, const char *endpoint, double now) {
    multiplayer_disconnect(client);
    if (!endpoint || strlen(endpoint) > MULTIPLAYER_ENDPOINT_MAX) {
        client->state = MULTIPLAYER_ERROR;
        mp_set_status(client, "НЕВЕРНЫЙ АДРЕС СЕРВЕРА");
        return 0;
    }
    snprintf(client->endpoint, sizeof client->endpoint, "%s", endpoint);
    if (!sockg_open_connected(&client->socket, endpoint, MULTIPLAYER_DEFAULT_PORT,
                              client->status, sizeof client->status)) {
        client->state = MULTIPLAYER_ERROR;
        return 0;
    }
    client->state = MULTIPLAYER_WAIT_INFO;
    client->request_attempts = 0;
    mp_set_status(client, "ОЖИДАНИЕ ОТВЕТА СЕРВЕРА");
    mp_send_info_request(client, now);
    return 1;
}

void multiplayer_disconnect(MultiplayerClient *client) {
    const unsigned char packet[] = {MP_PACKET_LEAVE};
    if (client->joined && sockg_is_open(&client->socket)) {
        (void)mp_send_packet(client, packet, sizeof packet);
    }
    sockg_close(&client->socket);
    mp_model_reset(client);
    client->joined = 0;
    client->player_id = 0;
    client->remote_player_count = 0;
    memset(&client->info, 0, sizeof client->info);
    client->state = MULTIPLAYER_IDLE;
    mp_set_status(client, "НЕ ПОДКЛЮЧЕНО");
}

int multiplayer_is_joined(const MultiplayerClient *client) { return client->joined; }
const char *multiplayer_status(const MultiplayerClient *client) { return client->status; }
const MultiplayerServerInfo *multiplayer_server_info(const MultiplayerClient *client) { return &client->info; }

const MultiplayerRemotePlayer *multiplayer_remote_players(const MultiplayerClient *client, int *count) {
    if (count) *count = client->remote_player_count;
    return client->remote_players;
}
