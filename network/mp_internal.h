#ifndef MP_INTERNAL_H
#define MP_INTERNAL_H

/* Константы и внутренние функции протокола многопользовательской игры. */

#include <stddef.h>

#include "network/multiplayer.h"

#define MP_RETRY_SECONDS        0.75
#define MP_MAX_ATTEMPTS         5
#define MP_PLAYERS_POLL_SECONDS 0.10
#define MP_DISCOVERY_SECONDS    2.00

#define MP_PACKET_INFO          1u
#define MP_PACKET_JOIN          2u
#define MP_PACKET_TRANSFORM     3u
#define MP_PACKET_PLAYERS       4u
#define MP_PACKET_LEAVE         5u
#define MP_PACKET_MODEL         6u

#define MP_MODEL_CHUNK          1024u
#define MP_MODEL_SIZE_MAX       (1024u * 1024u)
#define MP_MODEL_COUNT_MAX      16u

#define MP_DISCOVERY_PHASE_LAN  0
#define MP_DISCOVERY_PHASE_FILE 1

void mp_set_status(MultiplayerClient *client, const char *text);
int mp_send_packet(MultiplayerClient *client, const unsigned char *packet, size_t len);
void mp_send_info_request(MultiplayerClient *client, double now);
void mp_send_join_request(MultiplayerClient *client, double now);

int mp_parse_info_packet(const unsigned char *packet, size_t length,
                         MultiplayerServerInfo *info);
void mp_handle_packet(MultiplayerClient *client, const unsigned char *packet,
                      size_t length, double now);

void mp_model_reset(MultiplayerClient *client);
void mp_model_receive(MultiplayerClient *client, const unsigned char *packet, size_t len);
void mp_model_request_chunk(MultiplayerClient *client, double now);

int mp_browser_query_file(MultiplayerServerBrowser *browser);

#endif /* MP_INTERNAL_H */
