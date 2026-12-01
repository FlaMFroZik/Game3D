#ifndef NETWORK_BROWSER_H
#define NETWORK_BROWSER_H

/* Сведения о сервере [1] и браузер серверов локальной сети / servers.txt. */

#include <stdint.h>

#include "network/sockg.h"

#define MP_BROWSER_NAME_MAX        63
#define MP_BROWSER_MAP_MAX         255
#define MP_BROWSER_MAX_SERVERS     64
#define MP_BROWSER_SERVER_FILE_MAX 511

typedef struct {
    uint8_t max_players;
    uint8_t players;
    uint32_t tick;
    char name[MP_BROWSER_NAME_MAX + 1];
    char map[MP_BROWSER_MAP_MAX + 1];
} MultiplayerServerInfo;

typedef enum {
    MULTIPLAYER_DISCOVERY_IDLE = 0,
    MULTIPLAYER_DISCOVERY_SCANNING,
    MULTIPLAYER_DISCOVERY_FINISHED,
    MULTIPLAYER_DISCOVERY_ERROR
} MultiplayerDiscoveryState;

typedef struct {
    char endpoint[SOCKG_ENDPOINT_MAX + 1];
    MultiplayerServerInfo info;
} MultiplayerServerEntry;

typedef struct {
    SockgSocket socket;
    MultiplayerDiscoveryState state;
    char status[SOCKG_STATUS_MAX];
    char server_file[MP_BROWSER_SERVER_FILE_MAX + 1];
    double finish_at;
    int phase;
    int file_query_count;
    MultiplayerServerEntry servers[MP_BROWSER_MAX_SERVERS];
    int server_count;
} MultiplayerServerBrowser;

void multiplayer_server_browser_init(MultiplayerServerBrowser *browser);
int multiplayer_server_browser_start(MultiplayerServerBrowser *browser,
                                     const char *server_file, double now);
void multiplayer_server_browser_update(MultiplayerServerBrowser *browser, double now);
void multiplayer_server_browser_stop(MultiplayerServerBrowser *browser);
const char *multiplayer_server_browser_status(const MultiplayerServerBrowser *browser);
int multiplayer_server_browser_is_scanning(const MultiplayerServerBrowser *browser);
const MultiplayerServerEntry *multiplayer_server_browser_entries(
    const MultiplayerServerBrowser *browser, int *count);

#endif /* NETWORK_BROWSER_H */
