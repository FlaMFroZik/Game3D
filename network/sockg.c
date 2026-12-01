/* getaddrinfo в glibc при строгом -std=c11 виден только после POSIX feature
 * test macro. Он должен быть задан до любого системного заголовка. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#  define _POSIX_C_SOURCE 200112L
#endif

#include "network/sockg.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  define SOCKG_INVALID ((uintptr_t)INVALID_SOCKET)
#  define sockg_last_error() WSAGetLastError()
#  define SOCKG_WOULD_BLOCK(error) ((error) == WSAEWOULDBLOCK)
#else
#  include <arpa/inet.h>
#  include <fcntl.h>
#  include <netdb.h>
#  include <sys/socket.h>
#  include <unistd.h>
#  define SOCKG_INVALID ((uintptr_t)-1)
#  define sockg_last_error() errno
#  define SOCKG_WOULD_BLOCK(error) ((error) == EAGAIN || (error) == EWOULDBLOCK)
#endif

static void write_error(char *err, size_t err_size, const char *text) {
    if (err && err_size > 0) snprintf(err, err_size, "%s", text);
}

static void close_raw_handle(uintptr_t handle) {
#ifdef _WIN32
    closesocket((SOCKET)handle);
#else
    close((int)handle);
#endif
}

static int set_nonblocking(uintptr_t handle) {
#ifdef _WIN32
    u_long enabled = 1;
    return ioctlsocket((SOCKET)handle, FIONBIO, &enabled) == 0;
#else
    const int fd = (int)handle;
    const int flags = fcntl(fd, F_GETFL, 0);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

static int start_network(SockgSocket *sock, char *err, size_t err_size) {
#ifdef _WIN32
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        write_error(err, err_size, "НЕ УДАЛОСЬ ЗАПУСТИТЬ WINSOCK");
        return 0;
    }
    sock->winsock_started = 1;
#else
    (void)sock; (void)err; (void)err_size;
#endif
    return 1;
}

void sockg_init(SockgSocket *sock) {
    memset(sock, 0, sizeof *sock);
    sock->handle = SOCKG_INVALID;
}

int sockg_is_open(const SockgSocket *sock) { return sock && sock->open; }

void sockg_close(SockgSocket *sock) {
    if (!sock) return;
    if (sock->open) close_raw_handle(sock->handle);
    sock->handle = SOCKG_INVALID;
    sock->open = 0;
#ifdef _WIN32
    if (sock->winsock_started) { WSACleanup(); sock->winsock_started = 0; }
#endif
}

int sockg_split_endpoint(const char *endpoint, const char *default_port,
                         char *host, size_t host_size, char *port, size_t port_size) {
    const char *port_start = default_port ? default_port : "";
    size_t host_len = 0;
    if (!endpoint || endpoint[0] == '\0' || port_start[0] == '\0') return 0;

    if (endpoint[0] == '[') {
        const char *closing = strchr(endpoint, ']');
        if (!closing || closing == endpoint + 1) return 0;
        host_len = (size_t)(closing - endpoint - 1);
        if (closing[1] != '\0') {
            if (closing[1] != ':' || closing[2] == '\0') return 0;
            port_start = closing + 2;
        }
        if (host_len >= host_size) return 0;
        memcpy(host, endpoint + 1, host_len);
    } else {
        const char *last = strrchr(endpoint, ':'), *first = strchr(endpoint, ':');
        if (last && last == first) {
            if (last[1] == '\0') return 0;
            host_len = (size_t)(last - endpoint);
            port_start = last + 1;
        } else {
            host_len = strlen(endpoint);
        }
        if (host_len == 0 || host_len >= host_size) return 0;
        memcpy(host, endpoint, host_len);
    }

    if (strlen(port_start) >= port_size) return 0;
    host[host_len] = '\0';
    snprintf(port, port_size, "%s", port_start);
    return 1;
}

static int try_connect_addr(SockgSocket *sock, const struct addrinfo *addr) {
#ifdef _WIN32
    SOCKET h = socket(addr->ai_family, addr->ai_socktype, addr->ai_protocol);
    if (h == INVALID_SOCKET) return 0;
    if (connect(h, addr->ai_addr, (int)addr->ai_addrlen) != 0) { closesocket(h); return 0; }
    sock->handle = (uintptr_t)h;
#else
    const int h = socket(addr->ai_family, addr->ai_socktype, addr->ai_protocol);
    if (h < 0) return 0;
    if (connect(h, addr->ai_addr, addr->ai_addrlen) != 0) { close(h); return 0; }
    sock->handle = (uintptr_t)h;
#endif
    if (!set_nonblocking(sock->handle)) {
        close_raw_handle(sock->handle);
        sock->handle = SOCKG_INVALID;
        return 0;
    }
    sock->open = 1;
    return 1;
}

int sockg_open_connected(SockgSocket *sock, const char *endpoint,
                         const char *default_port, char *err, size_t err_size) {
    char host[SOCKG_ENDPOINT_MAX + 1], port[16];
    struct addrinfo hints = {0}, *addresses = NULL;

    sockg_close(sock);
    if (!sockg_split_endpoint(endpoint, default_port, host, sizeof host, port, sizeof port)) {
        write_error(err, err_size, "НЕВЕРНЫЙ АДРЕС СЕРВЕРА");
        return 0;
    }
    if (!start_network(sock, err, err_size)) return 0;

    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;
    if (getaddrinfo(host, port, &hints, &addresses) != 0) {
        write_error(err, err_size, "АДРЕС СЕРВЕРА НЕ НАЙДЕН");
        sockg_close(sock);
        return 0;
    }

    for (struct addrinfo *a = addresses; a; a = a->ai_next)
        if (try_connect_addr(sock, a)) break;
    freeaddrinfo(addresses);

    if (!sock->open) { sockg_close(sock); write_error(err, err_size, "НЕ УДАЛОСЬ ОТКРЫТЬ UDP-СОКЕТ"); return 0; }
    return 1;
}

int sockg_open_broadcast(SockgSocket *sock, char *err, size_t err_size) {
    int broadcast = 1;
    sockg_close(sock);
    if (!start_network(sock, err, err_size)) return 0;

#ifdef _WIN32
    const SOCKET h = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (h == INVALID_SOCKET) { sockg_close(sock); write_error(err, err_size, "НЕ УДАЛОСЬ ОТКРЫТЬ UDP-СОКЕТ"); return 0; }
    sock->handle = (uintptr_t)h; sock->open = 1;
    if (setsockopt(h, SOL_SOCKET, SO_BROADCAST, (const char *)&broadcast, sizeof broadcast) != 0) {
#else
    const int h = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (h < 0) { sockg_close(sock); write_error(err, err_size, "НЕ УДАЛОСЬ ОТКРЫТЬ UDP-СОКЕТ"); return 0; }
    sock->handle = (uintptr_t)h; sock->open = 1;
    if (setsockopt(h, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof broadcast) != 0) {
#endif
        sockg_close(sock); write_error(err, err_size, "НЕЛЬЗЯ ВКЛЮЧИТЬ UDP BROADCAST"); return 0;
    }
    if (!set_nonblocking(sock->handle)) {
        sockg_close(sock); write_error(err, err_size, "НЕЛЬЗЯ НАСТРОИТЬ UDP-СОКЕТ"); return 0;
    }
    return 1;
}

int sockg_send(const SockgSocket *sock, const void *data, size_t length) {
    if (!sockg_is_open(sock)) return 0;
#ifdef _WIN32
    const int n = send((SOCKET)sock->handle, (const char *)data, (int)length, 0);
    return n != SOCKET_ERROR && (size_t)n == length;
#else
    const ssize_t n = send((int)sock->handle, data, length, 0);
    return n >= 0 && (size_t)n == length;
#endif
}

static int send_datagram_to(const SockgSocket *sock, const void *data, size_t len,
                            const struct sockaddr *addr, socklen_t addr_len) {
#ifdef _WIN32
    const int n = sendto((SOCKET)sock->handle, (const char *)data, (int)len, 0, addr, (int)addr_len);
    return n != SOCKET_ERROR && (size_t)n == len;
#else
    const ssize_t n = sendto((int)sock->handle, data, len, 0, addr, addr_len);
    return n >= 0 && (size_t)n == len;
#endif
}

int sockg_send_broadcast(const SockgSocket *sock, uint16_t port, const void *data, size_t length) {
    struct sockaddr_in dst = {0};
    if (!sockg_is_open(sock)) return 0;
    dst.sin_family = AF_INET;
    dst.sin_port = htons(port);
    dst.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    return send_datagram_to(sock, data, length, (const struct sockaddr *)&dst, sizeof dst);
}

int sockg_send_to_endpoint(const SockgSocket *sock, const char *endpoint,
                           const char *default_port, const void *data, size_t length) {
    char host[SOCKG_ENDPOINT_MAX + 1], port[16];
    struct addrinfo hints = {0}, *addresses = NULL;
    int sent_any = 0;
    if (!sockg_is_open(sock) ||
        !sockg_split_endpoint(endpoint, default_port, host, sizeof host, port, sizeof port)) return 0;

    hints.ai_family = AF_INET; hints.ai_socktype = SOCK_DGRAM; hints.ai_protocol = IPPROTO_UDP;
    if (getaddrinfo(host, port, &hints, &addresses) != 0) return 0;
    for (struct addrinfo *a = addresses; a; a = a->ai_next)
        if (send_datagram_to(sock, data, length, a->ai_addr, (socklen_t)a->ai_addrlen)) sent_any = 1;
    freeaddrinfo(addresses);
    return sent_any;
}

SockgResult sockg_recv(const SockgSocket *sock, void *buffer, size_t capacity, size_t *received) {
    if (!sockg_is_open(sock)) return SOCKG_ERROR;
#ifdef _WIN32
    const int n = recv((SOCKET)sock->handle, (char *)buffer, (int)capacity, 0);
    if (n == SOCKET_ERROR) return SOCKG_WOULD_BLOCK(sockg_last_error()) ? SOCKG_EMPTY : SOCKG_ERROR;
#else
    const ssize_t n = recv((int)sock->handle, buffer, capacity, 0);
    if (n < 0) return SOCKG_WOULD_BLOCK(sockg_last_error()) ? SOCKG_EMPTY : SOCKG_ERROR;
#endif
    if (received) *received = (size_t)n;
    return SOCKG_OK;
}

SockgResult sockg_recv_from(const SockgSocket *sock, void *buffer, size_t capacity,
                            size_t *received, char *sender, size_t sender_size) {
    struct sockaddr_in src;
    char ip[INET_ADDRSTRLEN];
    if (!sockg_is_open(sock)) return SOCKG_ERROR;
    if (sender && sender_size > 0) sender[0] = '\0';
#ifdef _WIN32
    int slen = (int)sizeof src;
    const int n = recvfrom((SOCKET)sock->handle, (char *)buffer, (int)capacity, 0, (struct sockaddr *)&src, &slen);
    if (n == SOCKET_ERROR) return SOCKG_WOULD_BLOCK(sockg_last_error()) ? SOCKG_EMPTY : SOCKG_ERROR;
#else
    socklen_t slen = (socklen_t)sizeof src;
    const ssize_t n = recvfrom((int)sock->handle, buffer, capacity, 0, (struct sockaddr *)&src, &slen);
    if (n < 0) return SOCKG_WOULD_BLOCK(sockg_last_error()) ? SOCKG_EMPTY : SOCKG_ERROR;
#endif
    if (sender && sender_size > 0 && inet_ntop(AF_INET, &src.sin_addr, ip, sizeof ip))
        snprintf(sender, sender_size, "%s:%u", ip, (unsigned)ntohs(src.sin_port));
    if (received) *received = (size_t)n;
    return SOCKG_OK;
}

void sockg_write_u32_be(unsigned char *out, uint32_t value) {
    out[0] = (unsigned char)(value >> 24); out[1] = (unsigned char)(value >> 16);
    out[2] = (unsigned char)(value >> 8);  out[3] = (unsigned char)value;
}

uint32_t sockg_read_u32_be(const unsigned char *in) {
    return ((uint32_t)in[0] << 24) | ((uint32_t)in[1] << 16) |
           ((uint32_t)in[2] << 8)  |  (uint32_t)in[3];
}

void sockg_write_f32_be(unsigned char *out, float value) {
    uint32_t bits = 0; memcpy(&bits, &value, sizeof bits); sockg_write_u32_be(out, bits);
}

float sockg_read_f32_be(const unsigned char *in) {
    const uint32_t bits = sockg_read_u32_be(in);
    float value = 0.0f; memcpy(&value, &bits, sizeof value); return value;
}
