#include <stdio.h>
#include <string.h>

#include "network/multiplayer.h"

#define MP_PACKET_INFO          1u
#define MP_DISCOVERY_SECONDS    2.00
#define MP_DISCOVERY_PHASE_LAN  0
#define MP_DISCOVERY_PHASE_FILE 1

static void set_browser_status(MultiplayerServerBrowser *b, const char *text) {
    snprintf(b->status, sizeof b->status, "%s", text);
}

static void browser_finish(MultiplayerServerBrowser *b) {
    char text[SOCKG_STATUS_MAX];
    sockg_close(&b->socket);
    b->state = MULTIPLAYER_DISCOVERY_FINISHED;
    snprintf(text, sizeof text, "НАЙДЕНО СЕРВЕРОВ: %d", b->server_count);
    set_browser_status(b, text);
}

static void browser_add_server(MultiplayerServerBrowser *b, const char *ep,
                               const MultiplayerServerInfo *info) {
    for (int i = 0; i < b->server_count; i++) {
        if (strcmp(b->servers[i].endpoint, ep) == 0) {
            b->servers[i].info = *info;
            return;
        }
    }
    if (b->server_count >= MULTIPLAYER_MAX_SERVERS) return;
    MultiplayerServerEntry *e = &b->servers[b->server_count++];
    snprintf(e->endpoint, sizeof e->endpoint, "%s", ep);
    e->info = *info;
}

static char *trim_server_line(char *text) {
    while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n') text++;
    char *end = text + strlen(text);
    while (end > text) {
        const char c = end[-1];
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') break;
        *--end = '\0';
    }
    return text;
}

static int browser_query_file(MultiplayerServerBrowser *browser) {
    const unsigned char packet[] = {MP_PACKET_INFO};
    char line[MULTIPLAYER_SERVER_FILE_MAX + 2];
    int count = 0;

    if (browser->server_file[0] == '\0') return 0;
    FILE *file = fopen(browser->server_file, "rb");
    if (!file) return 0;

    while (fgets(line, sizeof line, file)) {
        char *comment = strchr(line, '#');
        if (!strchr(line, '\n') && !feof(file)) {
            int c;
            while ((c = fgetc(file)) != '\n' && c != EOF) { }
            continue;
        }
        if (comment) *comment = '\0';

        char *endpoint = trim_server_line(line);
        const size_t length = strlen(endpoint);
        if (length == 0 || length > MULTIPLAYER_ENDPOINT_MAX) continue;
        if (sockg_send_to_endpoint(&browser->socket, endpoint,
                                   MULTIPLAYER_DEFAULT_PORT,
                                   packet, sizeof packet)) {
            count++;
        }
    }

    fclose(file);
    return count;
}

static void begin_file_queries(MultiplayerServerBrowser *b, double now) {
    char text[SOCKG_STATUS_MAX];
    b->phase = MP_DISCOVERY_PHASE_FILE;
    b->file_query_count = browser_query_file(b);
    if (b->file_query_count == 0) { browser_finish(b); return; }
    b->finish_at = now + MP_DISCOVERY_SECONDS;
    snprintf(text, sizeof text, "ПРОВЕРКА СЕРВЕРОВ ИЗ ФАЙЛА: %d", b->file_query_count);
    set_browser_status(b, text);
}

void multiplayer_server_browser_init(MultiplayerServerBrowser *b) {
    memset(b, 0, sizeof *b);
    sockg_init(&b->socket);
    b->state = MULTIPLAYER_DISCOVERY_IDLE;
    set_browser_status(b, "ПОИСК НЕ ЗАПУЩЕН");
}

int multiplayer_server_browser_start(MultiplayerServerBrowser *b, const char *file, double now) {
    const unsigned char pkt[] = {MP_PACKET_INFO};
    if (file && strlen(file) > MULTIPLAYER_SERVER_FILE_MAX) {
        b->state = MULTIPLAYER_DISCOVERY_ERROR;
        set_browser_status(b, "СЛИШКОМ ДЛИННЫЙ ПУТЬ К СПИСКУ СЕРВЕРОВ");
        return 0;
    }

    sockg_close(&b->socket);
    b->server_count = b->file_query_count = 0;
    b->phase = MP_DISCOVERY_PHASE_LAN;
    snprintf(b->server_file, sizeof b->server_file, "%s", file ? file : "");

    if (!sockg_open_broadcast(&b->socket, b->status, sizeof b->status)) {
        b->state = MULTIPLAYER_DISCOVERY_ERROR;
        return 0;
    }
    if (!sockg_send_broadcast(&b->socket, MULTIPLAYER_DEFAULT_PORT_NUM, pkt, sizeof pkt)) {
        sockg_close(&b->socket);
        b->state = MULTIPLAYER_DISCOVERY_ERROR;
        set_browser_status(b, "ОШИБКА ОТПРАВКИ UDP BROADCAST");
        return 0;
    }

    b->finish_at = now + MP_DISCOVERY_SECONDS;
    b->state = MULTIPLAYER_DISCOVERY_SCANNING;
    set_browser_status(b, "ПОИСК СЕРВЕРОВ В ЛОКАЛЬНОЙ СЕТИ...");
    return 1;
}

void multiplayer_server_browser_update(MultiplayerServerBrowser *b, double now) {
    unsigned char pkt[2048];
    size_t n = 0;
    char ep[MULTIPLAYER_ENDPOINT_MAX + 1];

    if (b->state != MULTIPLAYER_DISCOVERY_SCANNING || !sockg_is_open(&b->socket)) return;

    for (;;) {
        MultiplayerServerInfo info;
        const SockgResult res = sockg_recv_from(&b->socket, pkt, sizeof pkt, &n, ep, sizeof ep);
        if (res == SOCKG_EMPTY) break;
        if (res == SOCKG_ERROR) {
            sockg_close(&b->socket);
            b->state = MULTIPLAYER_DISCOVERY_ERROR;
            set_browser_status(b, "ОШИБКА ПРИЁМА UDP BROADCAST");
            return;
        }
        if (n > 0 && ep[0] != '\0' && multiplayer_parse_info(pkt, n, &info)) {
            browser_add_server(b, ep, &info);
        }
    }

    if (now >= b->finish_at) {
        if (b->phase == MP_DISCOVERY_PHASE_LAN) begin_file_queries(b, now);
        else browser_finish(b);
    }
}

void multiplayer_server_browser_stop(MultiplayerServerBrowser *b) {
    sockg_close(&b->socket);
    b->state = MULTIPLAYER_DISCOVERY_IDLE;
    set_browser_status(b, "ПОИСК НЕ ЗАПУЩЕН");
}

const char *multiplayer_server_browser_status(const MultiplayerServerBrowser *b) { return b->status; }
int multiplayer_server_browser_is_scanning(const MultiplayerServerBrowser *b) { return b->state == MULTIPLAYER_DISCOVERY_SCANNING; }

const MultiplayerServerEntry *multiplayer_server_browser_entries(const MultiplayerServerBrowser *b, int *c) {
    if (c) *c = b->server_count;
    return b->servers;
}
