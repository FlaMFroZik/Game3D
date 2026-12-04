#ifndef MULTIPLAYER_H
#define MULTIPLAYER_H

/* ------------------------------------------------------------------
 * UDP-клиент многопользовательского режима, сглаживание (интерполяция /
 * экстраполяция) удалённых игроков и поиск серверов.
 *
 * Низкоуровневые операции с сокетами вынесены в network/sockg.*.
 * Точная раскладка датаграмм описана в README.md.
 * ------------------------------------------------------------------ */

#include <stddef.h>
#include <stdint.h>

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
    uint8_t max_players;
    uint8_t players;
    uint32_t tick;
    char name[MULTIPLAYER_NAME_MAX + 1];
    char map[MULTIPLAYER_MAP_MAX + 1];
} MultiplayerServerInfo;

typedef struct {
    float x, y, z;
    float look_x, look_y, look_z;
} MultiplayerRemotePlayer;

typedef struct {
    int active;
    int snapshots;
    MultiplayerRemotePlayer prev;
    MultiplayerRemotePlayer curr;
    float vx, vy, vz;
    double prev_time;
    double curr_time;
} MultiplayerSmoothTrack;

typedef struct {
    SockgSocket socket;
    MultiplayerState state;
    int joined;
    uint32_t player_id;
    char endpoint[MULTIPLAYER_ENDPOINT_MAX + 1];
    char status[SOCKG_STATUS_MAX];

    MultiplayerServerInfo info;
    MultiplayerRemotePlayer remote_players[MULTIPLAYER_MAX_REMOTE_PLAYERS];
    MultiplayerRemotePlayer smooth_players[MULTIPLAYER_MAX_REMOTE_PLAYERS];
    MultiplayerSmoothTrack  tracks[MULTIPLAYER_MAX_REMOTE_PLAYERS];
    int remote_player_count;
    int smooth_player_count;

    unsigned char *model_data;
    uint32_t model_index, model_offset, model_size;
    int model_attempts, models_done;
    double next_model_request_at;

    double last_request_at;
    int request_attempts;
    double last_send_at;
    double last_recv_at;

    double ptt_ms;
    double pending_transform_at;
    double pending_players_at;
} MultiplayerClient;

typedef enum {
    MULTIPLAYER_DISCOVERY_IDLE = 0,
    MULTIPLAYER_DISCOVERY_SCANNING,
    MULTIPLAYER_DISCOVERY_FINISHED,
    MULTIPLAYER_DISCOVERY_ERROR
} MultiplayerDiscoveryState;

typedef struct {
    char endpoint[MULTIPLAYER_ENDPOINT_MAX + 1];
    MultiplayerServerInfo info;
} MultiplayerServerEntry;

typedef struct {
    SockgSocket socket;
    MultiplayerDiscoveryState state;
    char status[SOCKG_STATUS_MAX];
    char server_file[MULTIPLAYER_SERVER_FILE_MAX + 1];
    double finish_at;
    int phase;
    int file_query_count;
    MultiplayerServerEntry servers[MULTIPLAYER_MAX_SERVERS];
    int server_count;
} MultiplayerServerBrowser;

void multiplayer_init(MultiplayerClient *client);
int multiplayer_connect(MultiplayerClient *client, const char *endpoint, double now);
void multiplayer_update(MultiplayerClient *client, double now);
void multiplayer_send_transform(MultiplayerClient *client,
                                float x, float y, float z,
                                float look_x, float look_y, float look_z,
                                double now);
void multiplayer_request_visible_players(MultiplayerClient *client, double now);
void multiplayer_disconnect(MultiplayerClient *client);

int multiplayer_is_joined(const MultiplayerClient *client);
double multiplayer_ptt_ms(const MultiplayerClient *client);
const char *multiplayer_status(const MultiplayerClient *client);
const MultiplayerServerInfo *multiplayer_server_info(const MultiplayerClient *client);
const MultiplayerRemotePlayer *multiplayer_remote_players(const MultiplayerClient *client,
                                                           int *count);

/* Интерполяция и экстраполяция удалённых игроков на момент кадра now. */
void multiplayer_smooth_reset(MultiplayerClient *client);
void multiplayer_smooth_ingest(MultiplayerClient *client, double now);
const MultiplayerRemotePlayer *multiplayer_sample_remote_players(
    MultiplayerClient *client, double now, int *count);

/* Строгий разбор пакета [1] (используется и клиентом, и браузером серверов). */
int multiplayer_parse_info(const unsigned char *packet, size_t length,
                           MultiplayerServerInfo *info);

void multiplayer_server_browser_init(MultiplayerServerBrowser *browser);
int multiplayer_server_browser_start(MultiplayerServerBrowser *browser,
                                     const char *server_file, double now);
void multiplayer_server_browser_update(MultiplayerServerBrowser *browser, double now);
void multiplayer_server_browser_stop(MultiplayerServerBrowser *browser);
const char *multiplayer_server_browser_status(const MultiplayerServerBrowser *browser);
int multiplayer_server_browser_is_scanning(const MultiplayerServerBrowser *browser);
const MultiplayerServerEntry *multiplayer_server_browser_entries(
    const MultiplayerServerBrowser *browser, int *count);

#endif /* MULTIPLAYER_H */
