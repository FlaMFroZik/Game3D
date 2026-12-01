#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#  define _POSIX_C_SOURCE 200112L
#endif

#include "network/sockg_internal.h"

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

int sockg_send_broadcast(const SockgSocket *sock, uint16_t port,
                         const void *data, size_t length) {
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

    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;
    if (getaddrinfo(host, port, &hints, &addresses) != 0) return 0;

    for (struct addrinfo *a = addresses; a; a = a->ai_next) {
        if (send_datagram_to(sock, data, length, a->ai_addr, (socklen_t)a->ai_addrlen)) sent_any = 1;
    }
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
