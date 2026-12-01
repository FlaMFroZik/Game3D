#ifndef MULTIPLAYER_H
#define MULTIPLAYER_H

/* UDP-клиент многопользовательского режима (протокол и игровая логика).
 * Низкоуровневые операции с сокетами вынесены в network/sockg.*. */

#include <stdint.h>

#include "network/browser.h"
#include "network/sockg.h"

#define MULTIPLAYER_DEFAULT_PORT        "27015"
#define MULTIPLAYER_DEFAULT_PORT_NUM    27015u
#define MULTIPLAYER_ENDPOINT_MAX        SOCKG_ENDPOINT_MAX
#define MULTIPLAYER_NAME_MAX            63
#define MULTIPLAYER_MAP_MAX             255
#define MULTIPLAYER_MAX_REMOTE_PLAYERS  64
#define MULTIPLAYER_MAX_SERVERS         64
#define MULTIPLAYER_SERVER_FILE_MAX     511

typedef enum {
    MULTIPLAYER_IDLE = 0,
    MULTIPLAYER_WAIT_INFO,
    MULTIPLAYER_WAIT_JOIN,
    MULTIPLAYER_READY,
    MULTIPLAYER_FULL,
    MULTIPLAYER_TIMEOUT,
    MULTIPLAYER_ERROR
} MultiplayerState;

typedef struct {
    float x, y, z;
    float look_x, look_y, look_z;
} MultiplayerRemotePlayer;

typedef struct {
    SockgSocket socket;
    MultiplayerState state;
    int joined;
    uint32_t player_id;
    char endpoint[MULTIPLAYER_ENDPOINT_MAX + 1];
    char status[SOCKG_STATUS_MAX];

    MultiplayerServerInfo info;
    MultiplayerRemotePlayer remote_players[MULTIPLAYER_MAX_REMOTE_PLAYERS];
    int remote_player_count;

    unsigned char *model_data;
    uint32_t model_index, model_offset, model_size;
    int model_attempts, models_done;
    double next_model_request_at;

    double last_request_at;
    int request_attempts;
    double next_players_request_at;
} MultiplayerClient;

void multiplayer_init(MultiplayerClient *client);
int multiplayer_connect(MultiplayerClient *client, const char *endpoint, double now);
void multiplayer_update(MultiplayerClient *client, double now);
void multiplayer_send_transform(MultiplayerClient *client,
                                float x, float y, float z,
                                float look_x, float look_y, float look_z);
void multiplayer_request_visible_players(MultiplayerClient *client, double now);
void multiplayer_disconnect(MultiplayerClient *client);

int multiplayer_is_joined(const MultiplayerClient *client);
const char *multiplayer_status(const MultiplayerClient *client);
const MultiplayerServerInfo *multiplayer_server_info(const MultiplayerClient *client);
const MultiplayerRemotePlayer *multiplayer_remote_players(const MultiplayerClient *client,
                                                           int *count);

#endif /* MULTIPLAYER_H */
