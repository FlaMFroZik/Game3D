#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#  define _POSIX_C_SOURCE 200112L
#endif

#include "network/sockg_internal.h"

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
    if (!sockg_set_nonblocking(sock->handle)) {
        sockg_close_raw(sock->handle);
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
        sockg_write_error(err, err_size, "НЕВЕРНЫЙ АДРЕС СЕРВЕРА");
        return 0;
    }
    if (!sockg_start_network(sock, err, err_size)) return 0;

    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;
    if (getaddrinfo(host, port, &hints, &addresses) != 0) {
        sockg_write_error(err, err_size, "АДРЕС СЕРВЕРА НЕ НАЙДЕН");
        sockg_close(sock);
        return 0;
    }

    for (struct addrinfo *a = addresses; a; a = a->ai_next) {
        if (try_connect_addr(sock, a)) break;
    }
    freeaddrinfo(addresses);

    if (!sock->open) {
        sockg_close(sock);
        sockg_write_error(err, err_size, "НЕ УДАЛОСЬ ОТКРЫТЬ UDP-СОКЕТ");
        return 0;
    }
    return 1;
}

int sockg_open_broadcast(SockgSocket *sock, char *err, size_t err_size) {
    int broadcast = 1;
    sockg_close(sock);
    if (!sockg_start_network(sock, err, err_size)) return 0;

#ifdef _WIN32
    const SOCKET h = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (h == INVALID_SOCKET) { sockg_close(sock); sockg_write_error(err, err_size, "НЕ УДАЛОСЬ ОТКРЫТЬ UDP-СОКЕТ"); return 0; }
    sock->handle = (uintptr_t)h; sock->open = 1;
    if (setsockopt(h, SOL_SOCKET, SO_BROADCAST, (const char *)&broadcast, sizeof broadcast) != 0) {
#else
    const int h = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (h < 0) { sockg_close(sock); sockg_write_error(err, err_size, "НЕ УДАЛОСЬ ОТКРЫТЬ UDP-СОКЕТ"); return 0; }
    sock->handle = (uintptr_t)h; sock->open = 1;
    if (setsockopt(h, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof broadcast) != 0) {
#endif
        sockg_close(sock);
        sockg_write_error(err, err_size, "НЕЛЬЗЯ ВКЛЮЧИТЬ UDP BROADCAST");
        return 0;
    }
    if (!sockg_set_nonblocking(sock->handle)) {
        sockg_close(sock);
        sockg_write_error(err, err_size, "НЕЛЬЗЯ НАСТРОИТЬ UDP-СОКЕТ");
        return 0;
    }
    return 1;
}
