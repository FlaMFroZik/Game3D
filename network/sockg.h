#ifndef SOCKG_H
#define SOCKG_H

/* ------------------------------------------------------------------
 * Абстракция неблокирующих UDP-сокетов и бинарного кодирования.
 *
 * Прячет платформенные заголовки и различия Winsock / POSIX от логики
 * сетевой игры (network/multiplayer.*).
 * ------------------------------------------------------------------ */

#include <stddef.h>
#include <stdint.h>

#define SOCKG_ENDPOINT_MAX 255
#define SOCKG_STATUS_MAX   128

typedef enum {
    SOCKG_OK = 0,
    SOCKG_EMPTY,   /* новых датаграмм в неблокирующем сокете сейчас нет */
    SOCKG_ERROR
} SockgResult;

typedef struct {
    /* uintptr_t позволяет не тянуть платформенные socket-заголовки в игру. */
    uintptr_t handle;
    int open;
    int winsock_started;
} SockgSocket;

/* Начальное закрытое состояние сокета. */
void sockg_init(SockgSocket *sock);

/* Открыт ли сейчас сокет. */
int sockg_is_open(const SockgSocket *sock);

/* Закрывает сокет (и завершает Winsock, если запускался для него).
 * Безопасно вызывать повторно и для не открытого сокета. */
void sockg_close(SockgSocket *sock);

/* Разбирает строку host:port (поддерживается IPv6 в скобках [::1]:port и без
 * них). Если порт не указан, записывает default_port. Возвращает 1 при успехе. */
int sockg_split_endpoint(const char *endpoint, const char *default_port,
                         char *host, size_t host_size,
                         char *port, size_t port_size);

/* Открывает неблокирующий UDP-сокет, привязанный (connect) к endpoint.
 * При неудаче закрывает сокет, пишет причину в err и возвращает 0. */
int sockg_open_connected(SockgSocket *sock, const char *endpoint,
                         const char *default_port,
                         char *err, size_t err_size);

/* Открывает неблокирующий IPv4 UDP-сокет с разрешённым SO_BROADCAST.
 * При неудаче закрывает сокет, пишет причину в err и возвращает 0. */
int sockg_open_broadcast(SockgSocket *sock, char *err, size_t err_size);

/* Отправляет датаграмму в подключённый сокет. Возвращает 1 при успехе. */
int sockg_send(const SockgSocket *sock, const void *data, size_t length);

/* Отправляет IPv4 UDP broadcast на 255.255.255.255:port. */
int sockg_send_broadcast(const SockgSocket *sock, uint16_t port,
                         const void *data, size_t length);

/* Разрешает IPv4-адрес endpoint и отправляет датаграмму каждому найденному
 * адресу. Возвращает 1, если отправлена хотя бы одна датаграмма. */
int sockg_send_to_endpoint(const SockgSocket *sock, const char *endpoint,
                           const char *default_port,
                           const void *data, size_t length);

/* Читает одну датаграмму из подключённого сокета.
 * SOCKG_OK — пакет прочитан (размер в *received);
 * SOCKG_EMPTY — очередь приёма пуста;
 * SOCKG_ERROR — ошибка сокета. */
SockgResult sockg_recv(const SockgSocket *sock, void *buffer, size_t capacity,
                       size_t *received);

/* Читает одну датаграмму и записывает адрес отправителя как "ip:port"
 * (пустая строка в sender, если адрес отправителя не удалось разобрать). */
SockgResult sockg_recv_from(const SockgSocket *sock,
                            void *buffer, size_t capacity, size_t *received,
                            char *sender, size_t sender_size);

/* Сетевой порядок байтов (big-endian) для чисел протокола. */
void sockg_write_u32_be(unsigned char *out, uint32_t value);
uint32_t sockg_read_u32_be(const unsigned char *in);
void sockg_write_f32_be(unsigned char *out, float value);
float sockg_read_f32_be(const unsigned char *in);

#endif /* SOCKG_H */
