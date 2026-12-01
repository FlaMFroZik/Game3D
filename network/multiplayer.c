#include "network/multiplayer.h"

#include "model/emf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* У UDP нет гарантии доставки, поэтому запрос сведений и вход повторяются
 * несколько раз. На сервере повторный [2] от того же endpoint должен
 * возвращать уже назначенный ID, а не создавать второго игрока. */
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

/* ---------- Вспомогательные функции клиента ---------- */

static void set_status(MultiplayerClient *client, const char *text) {
    snprintf(client->status, sizeof client->status, "%s", text);
}

static void set_browser_status(MultiplayerServerBrowser *browser, const char *text) {
    snprintf(browser->status, sizeof browser->status, "%s", text);
}

static int send_packet(MultiplayerClient *client, const unsigned char *packet,
                       size_t length) {
    if (!sockg_send(&client->socket, packet, length)) {
        set_status(client, "ОШИБКА ОТПРАВКИ UDP");
        return 0;
    }
    return 1;
}

static void send_info_request(MultiplayerClient *client, double now) {
    const unsigned char packet[] = {MP_PACKET_INFO};
    (void)send_packet(client, packet, sizeof packet);
    /* Даже локальная ошибка send не должна превратить ожидание в бесконечный
     * вызов send на каждом кадре. */
    client->last_request_at = now;
    client->request_attempts++;
}

static void send_join_request(MultiplayerClient *client, double now) {
    const unsigned char packet[] = {MP_PACKET_JOIN};
    (void)send_packet(client, packet, sizeof packet);
    client->last_request_at = now;
    client->request_attempts++;
}

/* ---------- Разбор пакетов протокола ---------- */

/* name может быть UTF-8, а map для каталога серверов сознательно ограничен
 * печатным ASCII: это имя локального файла, которое должно быть одинаково на
 * разных клиентах. Строка длиннее поля не считается корректной, а не молча
 * обрезается. */
static int copy_zero_terminated(char *out, size_t out_size,
                                const unsigned char *packet, size_t length,
                                size_t *offset, int printable_ascii) {
    const size_t start = *offset;
    size_t end = start;
    size_t copy_length;

    while (end < length && packet[end] != 0) {
        if (printable_ascii && (packet[end] < 0x20 || packet[end] > 0x7e)) {
            return 0;
        }
        end++;
    }
    if (end == length) return 0;

    copy_length = end - start;
    if (copy_length >= out_size) return 0;
    memcpy(out, packet + start, copy_length);
    out[copy_length] = '\0';
    *offset = end + 1;
    return 1;
}

/* Строгая проверка [1]. Она одновременно проверяет точный размер датаграммы:
 * после завершающего нуля map не допускается ни одного байта. */
static int parse_info_packet(const unsigned char *packet, size_t length,
                             MultiplayerServerInfo *info) {
    size_t offset = 7;

    if (!packet || !info || length < offset || packet[0] != MP_PACKET_INFO ||
        !copy_zero_terminated(info->name, sizeof info->name,
                              packet, length, &offset, 0) ||
        !copy_zero_terminated(info->map, sizeof info->map,
                              packet, length, &offset, 1) ||
        offset != length || packet[2] > packet[1]) {
        return 0;
    }

    info->max_players = packet[1];
    info->players = packet[2];
    info->tick = sockg_read_u32_be(packet + 3);
    return 1;
}

static void receive_info(MultiplayerClient *client, const unsigned char *packet,
                         size_t length, double now) {
    MultiplayerServerInfo info;

    /* [1][max_players:u8][players:u8][tick:u32][name:\0][map:\0] */
    if (!parse_info_packet(packet, length, &info)) {
        set_status(client, "НЕВЕРНЫЙ ОТВЕТ [1] СЕРВЕРА");
        client->state = MULTIPLAYER_ERROR;
        return;
    }

    client->info = info;
    client->state = MULTIPLAYER_WAIT_JOIN;
    client->request_attempts = 0;
    set_status(client, "ЗАПРОС МЕСТА НА СЕРВЕРЕ");
    send_join_request(client, now);
}

static void receive_join(MultiplayerClient *client, const unsigned char *packet,
                         size_t length) {
    if (length == 1) {
        client->state = MULTIPLAYER_FULL;
        set_status(client, "СЕРВЕР ПОЛОН");
        return;
    }
    if (length != 5) {
        client->state = MULTIPLAYER_ERROR;
        set_status(client, "НЕВЕРНЫЙ ОТВЕТ [2] СЕРВЕРА");
        return;
    }

    client->player_id = sockg_read_u32_be(packet + 1);
    client->joined = 1;
    client->state = MULTIPLAYER_READY;
    client->next_players_request_at = 0.0;
    set_status(client, "ПОДКЛЮЧЕНО ПО UDP");
}

static void receive_visible_players(MultiplayerClient *client,
                                    const unsigned char *packet, size_t length) {
    size_t offset = 1;
    int count = 0;

    /* Каждая запись имеет фиксированные 24 байта f32. [0] нужен между
     * соседними записями; завершающий [0] после последней также принимается.
     * Нельзя искать разделитель до записи: первый байт корректного float
     * (например x = 0) тоже может быть нулём. */
    while (offset < length) {
        MultiplayerRemotePlayer *player;
        if (length - offset < 24) {
            set_status(client, "НЕВЕРНЫЙ ОТВЕТ [4] СЕРВЕРА");
            return;
        }
        if (count >= MULTIPLAYER_MAX_REMOTE_PLAYERS) {
            /* Остальные записи пакета не нужны клиенту, но это не ошибка. */
            break;
        }

        player = &client->remote_players[count];
        player->x = sockg_read_f32_be(packet + offset); offset += 4;
        player->y = sockg_read_f32_be(packet + offset); offset += 4;
        player->z = sockg_read_f32_be(packet + offset); offset += 4;
        player->look_x = sockg_read_f32_be(packet + offset); offset += 4;
        player->look_y = sockg_read_f32_be(packet + offset); offset += 4;
        player->look_z = sockg_read_f32_be(packet + offset); offset += 4;
        count++;

        if (offset == length) break;
        if (packet[offset] != 0) {
            set_status(client, "НЕВЕРНЫЙ РАЗДЕЛИТЕЛЬ [4]");
            return;
        }
        offset++;
    }
    client->remote_player_count = count;
}

/* ---------- Загрузка моделей [6] ---------- */

static void reset_model_download(MultiplayerClient *client) {
    free(client->model_data);
    client->model_data = NULL;
    client->model_index = 0;
    client->model_offset = 0;
    client->model_size = 0;
    client->model_attempts = 0;
    client->models_done = 0;
    client->next_model_request_at = 0.0;
}

/* Имена файлов задаёт клиент. Режим x не перезаписывает существующие файлы. */
static void save_model(MultiplayerClient *client) {
    char path[64];
    FILE *file;
    int ok;
    EmfMesh mesh;

    snprintf(path, sizeof path, "server-model-%u-%u.emf",
             (unsigned)client->player_id, (unsigned)client->model_index);
    file = fopen(path, "wbx");
    if (!file) {
        perror(path);
        return;
    }

    ok = fwrite(client->model_data, 1, client->model_size, file) == client->model_size;
    if (fclose(file) != 0) ok = 0;

    if (ok && emf_load(path, &mesh)) {
        emf_free(&mesh);
        printf("Downloaded model: %s\n", path);
    } else {
        remove(path);
        fprintf(stderr, "Invalid or incomplete model: %s\n", path);
    }
}

static void receive_model(MultiplayerClient *client,
                          const unsigned char *packet, size_t length) {
    uint32_t size;
    uint32_t chunk;

    if (client->state != MULTIPLAYER_READY || client->models_done ||
        !client->model_attempts || length < 17) {
        return;
    }
    if (sockg_read_u32_be(packet + 1) != client->player_id ||
        sockg_read_u32_be(packet + 5) != client->model_index ||
        sockg_read_u32_be(packet + 9) != client->model_offset) {
        return;
    }

    size = sockg_read_u32_be(packet + 13);
    if (size == 0 && length == 17 && client->model_offset == 0) {
        client->models_done = 1;
        return;
    }
    if (size > MP_MODEL_SIZE_MAX || size <= client->model_offset ||
        (client->model_data && client->model_size != size)) {
        return;
    }

    chunk = size - client->model_offset;
    if (chunk > MP_MODEL_CHUNK) chunk = MP_MODEL_CHUNK;
    if (length != 17 + chunk) return;

    if (!client->model_data) {
        client->model_data = malloc(size);
        if (!client->model_data) {
            client->models_done = 1;
            return;
        }
        client->model_size = size;
    }

    memcpy(client->model_data + client->model_offset, packet + 17, chunk);
    client->model_offset += chunk;
    client->model_attempts = 0;
    client->next_model_request_at = 0.0;

    if (client->model_offset == size) {
        save_model(client);
        free(client->model_data);
        client->model_data = NULL;
        client->model_offset = 0;
        if (++client->model_index == MP_MODEL_COUNT_MAX) {
            client->models_done = 1;
        }
    }
}

static void request_model_chunk(MultiplayerClient *client, double now) {
    unsigned char packet[13];

    if (client->models_done || now < client->next_model_request_at) return;
    if (client->model_attempts >= MP_MAX_ATTEMPTS) {
        free(client->model_data);
        client->model_data = NULL;
        client->models_done = 1;
        return;
    }

    packet[0] = MP_PACKET_MODEL;
    sockg_write_u32_be(packet + 1, client->player_id);
    sockg_write_u32_be(packet + 5, client->model_index);
    sockg_write_u32_be(packet + 9, client->model_offset);
    (void)send_packet(client, packet, sizeof packet);
    client->model_attempts++;
    client->next_model_request_at = now + MP_RETRY_SECONDS;
}

static void handle_packet(MultiplayerClient *client, const unsigned char *packet,
                          size_t length, double now) {
    if (length == 0) return;

    switch (packet[0]) {
        case MP_PACKET_INFO:
            if (client->state == MULTIPLAYER_WAIT_INFO) {
                receive_info(client, packet, length, now);
            }
            break;
        case MP_PACKET_JOIN:
            if (client->state == MULTIPLAYER_WAIT_JOIN) {
                receive_join(client, packet, length);
            }
            break;
        case MP_PACKET_MODEL:
            receive_model(client, packet, length);
            break;
        case MP_PACKET_PLAYERS:
            if (client->joined) receive_visible_players(client, packet, length);
            break;
        case MP_PACKET_TRANSFORM:
            /* [3] — подтверждение последней позиции; дополнительного тела нет. */
            break;
        default:
            /* Неизвестные пакеты от подключённого UDP endpoint игнорируются. */
            break;
    }
}

/* ---------- Публичный API клиента ---------- */

void multiplayer_init(MultiplayerClient *client) {
    memset(client, 0, sizeof *client);
    sockg_init(&client->socket);
    client->state = MULTIPLAYER_IDLE;
    set_status(client, "НЕ ПОДКЛЮЧЕНО");
}

int multiplayer_connect(MultiplayerClient *client, const char *endpoint,
                        double now) {
    multiplayer_disconnect(client);
    client->remote_player_count = 0;
    memset(&client->info, 0, sizeof client->info);
    client->player_id = 0;

    if (!endpoint || strlen(endpoint) > MULTIPLAYER_ENDPOINT_MAX) {
        client->state = MULTIPLAYER_ERROR;
        set_status(client, "НЕВЕРНЫЙ АДРЕС СЕРВЕРА");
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
    set_status(client, "ОЖИДАНИЕ ОТВЕТА СЕРВЕРА");
    send_info_request(client, now);
    return 1;
}

void multiplayer_update(MultiplayerClient *client, double now) {
    unsigned char packet[2048];
    size_t received = 0;

    if (!sockg_is_open(&client->socket)) return;

    for (;;) {
        const SockgResult result = sockg_recv(&client->socket, packet,
                                              sizeof packet, &received);
        if (result == SOCKG_EMPTY) break;
        if (result == SOCKG_ERROR) {
            set_status(client, "ОШИБКА ПРИЁМА UDP");
            client->state = MULTIPLAYER_ERROR;
            break;
        }
        handle_packet(client, packet, received, now);
    }

    if (client->state == MULTIPLAYER_READY) {
        request_model_chunk(client, now);
    }

    if (client->state != MULTIPLAYER_WAIT_INFO &&
        client->state != MULTIPLAYER_WAIT_JOIN) {
        return;
    }
    if (now - client->last_request_at < MP_RETRY_SECONDS) return;

    if (client->request_attempts >= MP_MAX_ATTEMPTS) {
        client->state = MULTIPLAYER_TIMEOUT;
        set_status(client, "СЕРВЕР НЕ ОТВЕТИЛ");
        return;
    }

    if (client->state == MULTIPLAYER_WAIT_INFO) {
        send_info_request(client, now);
    } else {
        send_join_request(client, now);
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
    (void)send_packet(client, packet, sizeof packet);
}

void multiplayer_request_visible_players(MultiplayerClient *client, double now) {
    unsigned char packet[5];

    if (!client->joined || !sockg_is_open(&client->socket) ||
        now < client->next_players_request_at) {
        return;
    }

    packet[0] = MP_PACKET_PLAYERS;
    sockg_write_u32_be(packet + 1, client->player_id);
    if (send_packet(client, packet, sizeof packet)) {
        client->next_players_request_at = now + MP_PLAYERS_POLL_SECONDS;
    }
}

void multiplayer_disconnect(MultiplayerClient *client) {
    const unsigned char packet[] = {MP_PACKET_LEAVE};

    if (client->joined && sockg_is_open(&client->socket)) {
        /* Требуемый протоколом [5]. Сервер узнаёт сессию по UDP endpoint. */
        (void)send_packet(client, packet, sizeof packet);
    }
    sockg_close(&client->socket);
    reset_model_download(client);
    client->joined = 0;
    client->player_id = 0;
    client->remote_player_count = 0;
    client->state = MULTIPLAYER_IDLE;
    set_status(client, "НЕ ПОДКЛЮЧЕНО");
}

int multiplayer_is_joined(const MultiplayerClient *client) {
    return client->joined;
}

const char *multiplayer_status(const MultiplayerClient *client) {
    return client->status;
}

const MultiplayerServerInfo *multiplayer_server_info(const MultiplayerClient *client) {
    return &client->info;
}

const MultiplayerRemotePlayer *multiplayer_remote_players(const MultiplayerClient *client,
                                                           int *count) {
    if (count) *count = client->remote_player_count;
    return client->remote_players;
}

/* ---------- Поиск серверов ---------- */

static void browser_finish(MultiplayerServerBrowser *browser) {
    char text[SOCKG_STATUS_MAX];

    sockg_close(&browser->socket);
    browser->state = MULTIPLAYER_DISCOVERY_FINISHED;
    snprintf(text, sizeof text, "НАЙДЕНО СЕРВЕРОВ: %d", browser->server_count);
    set_browser_status(browser, text);
}

static void browser_add_server(MultiplayerServerBrowser *browser,
                               const char *endpoint,
                               const MultiplayerServerInfo *info) {
    for (int i = 0; i < browser->server_count; i++) {
        MultiplayerServerEntry *entry = &browser->servers[i];
        if (strcmp(entry->endpoint, endpoint) == 0) {
            entry->info = *info;
            return;
        }
    }

    if (browser->server_count >= MULTIPLAYER_MAX_SERVERS) return;

    MultiplayerServerEntry *entry = &browser->servers[browser->server_count++];
    snprintf(entry->endpoint, sizeof entry->endpoint, "%s", endpoint);
    entry->info = *info;
}

static char *trim_server_line(char *text) {
    char *end;

    while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n') text++;
    end = text + strlen(text);
    while (end > text) {
        const char c = end[-1];
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') break;
        *--end = '\0';
    }
    return text;
}

/* Отдельная строка файла — конкретный кандидат. Ответы всё равно проходят
 * ту же строгую parse_info_packet-проверку, что и ответы broadcast. */
static int browser_query_file(MultiplayerServerBrowser *browser) {
    const unsigned char packet[] = {MP_PACKET_INFO};
    FILE *file;
    char line[MULTIPLAYER_SERVER_FILE_MAX + 2];
    int count = 0;

    if (browser->server_file[0] == '\0') return 0;
    file = fopen(browser->server_file, "rb");
    if (!file) return 0;

    while (fgets(line, sizeof line, file)) {
        char *comment = strchr(line, '#');
        char *endpoint;
        size_t length;

        /* Не принимаем оборванную строку как частичный адрес. */
        if (!strchr(line, '\n') && !feof(file)) {
            int c;
            while ((c = fgetc(file)) != '\n' && c != EOF) { }
            continue;
        }
        if (comment) *comment = '\0';
        endpoint = trim_server_line(line);
        length = strlen(endpoint);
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

static void browser_begin_file_queries(MultiplayerServerBrowser *browser, double now) {
    char text[SOCKG_STATUS_MAX];

    browser->phase = MP_DISCOVERY_PHASE_FILE;
    browser->file_query_count = browser_query_file(browser);
    if (browser->file_query_count == 0) {
        browser_finish(browser);
        return;
    }

    browser->finish_at = now + MP_DISCOVERY_SECONDS;
    snprintf(text, sizeof text, "ПРОВЕРКА СЕРВЕРОВ ИЗ ФАЙЛА: %d",
             browser->file_query_count);
    set_browser_status(browser, text);
}

void multiplayer_server_browser_init(MultiplayerServerBrowser *browser) {
    memset(browser, 0, sizeof *browser);
    sockg_init(&browser->socket);
    browser->state = MULTIPLAYER_DISCOVERY_IDLE;
    set_browser_status(browser, "ПОИСК НЕ ЗАПУЩЕН");
}

int multiplayer_server_browser_start(MultiplayerServerBrowser *browser,
                                     const char *server_file, double now) {
    const unsigned char packet[] = {MP_PACKET_INFO};

    if (server_file && strlen(server_file) > MULTIPLAYER_SERVER_FILE_MAX) {
        browser->state = MULTIPLAYER_DISCOVERY_ERROR;
        set_browser_status(browser, "СЛИШКОМ ДЛИННЫЙ ПУТЬ К СПИСКУ СЕРВЕРОВ");
        return 0;
    }

    sockg_close(&browser->socket);
    browser->server_count = 0;
    browser->file_query_count = 0;
    browser->phase = MP_DISCOVERY_PHASE_LAN;
    snprintf(browser->server_file, sizeof browser->server_file, "%s",
             server_file ? server_file : "");

    if (!sockg_open_broadcast(&browser->socket,
                              browser->status, sizeof browser->status)) {
        browser->state = MULTIPLAYER_DISCOVERY_ERROR;
        return 0;
    }

    if (!sockg_send_broadcast(&browser->socket, MULTIPLAYER_DEFAULT_PORT_NUM,
                              packet, sizeof packet)) {
        sockg_close(&browser->socket);
        browser->state = MULTIPLAYER_DISCOVERY_ERROR;
        set_browser_status(browser, "ОШИБКА ОТПРАВКИ UDP BROADCAST");
        return 0;
    }

    browser->finish_at = now + MP_DISCOVERY_SECONDS;
    browser->state = MULTIPLAYER_DISCOVERY_SCANNING;
    set_browser_status(browser, "ПОИСК СЕРВЕРОВ В ЛОКАЛЬНОЙ СЕТИ...");
    return 1;
}

void multiplayer_server_browser_update(MultiplayerServerBrowser *browser, double now) {
    unsigned char packet[2048];
    size_t received = 0;
    char endpoint[MULTIPLAYER_ENDPOINT_MAX + 1];

    if (browser->state != MULTIPLAYER_DISCOVERY_SCANNING ||
        !sockg_is_open(&browser->socket)) {
        return;
    }

    for (;;) {
        MultiplayerServerInfo info;
        const SockgResult result = sockg_recv_from(
            &browser->socket, packet, sizeof packet, &received,
            endpoint, sizeof endpoint);

        if (result == SOCKG_EMPTY) break;
        if (result == SOCKG_ERROR) {
            sockg_close(&browser->socket);
            browser->state = MULTIPLAYER_DISCOVERY_ERROR;
            set_browser_status(browser, "ОШИБКА ПРИЁМА UDP BROADCAST");
            return;
        }

        if (received == 0 || endpoint[0] == '\0' ||
            !parse_info_packet(packet, received, &info)) {
            /* Пакет не является строго корректным ответом [1]. */
            continue;
        }
        browser_add_server(browser, endpoint, &info);
    }

    if (now >= browser->finish_at) {
        if (browser->phase == MP_DISCOVERY_PHASE_LAN) {
            browser_begin_file_queries(browser, now);
        } else {
            browser_finish(browser);
        }
    }
}

void multiplayer_server_browser_stop(MultiplayerServerBrowser *browser) {
    sockg_close(&browser->socket);
    browser->state = MULTIPLAYER_DISCOVERY_IDLE;
    set_browser_status(browser, "ПОИСК НЕ ЗАПУЩЕН");
}

const char *multiplayer_server_browser_status(const MultiplayerServerBrowser *browser) {
    return browser->status;
}

int multiplayer_server_browser_is_scanning(const MultiplayerServerBrowser *browser) {
    return browser->state == MULTIPLAYER_DISCOVERY_SCANNING;
}

const MultiplayerServerEntry *multiplayer_server_browser_entries(
    const MultiplayerServerBrowser *browser, int *count) {
    if (count) *count = browser->server_count;
    return browser->servers;
}
