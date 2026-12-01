#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#  define _POSIX_C_SOURCE 200112L
#endif

#include "network/sockg_internal.h"

void sockg_write_error(char *err, size_t err_size, const char *text) {
    if (err && err_size > 0) snprintf(err, err_size, "%s", text);
}

void sockg_close_raw(uintptr_t handle) {
#ifdef _WIN32
    closesocket((SOCKET)handle);
#else
    close((int)handle);
#endif
}

int sockg_set_nonblocking(uintptr_t handle) {
#ifdef _WIN32
    u_long enabled = 1;
    return ioctlsocket((SOCKET)handle, FIONBIO, &enabled) == 0;
#else
    const int fd = (int)handle;
    const int flags = fcntl(fd, F_GETFL, 0);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

int sockg_start_network(SockgSocket *sock, char *err, size_t err_size) {
#ifdef _WIN32
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        sockg_write_error(err, err_size, "НЕ УДАЛОСЬ ЗАПУСТИТЬ WINSOCK");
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

int sockg_is_open(const SockgSocket *sock) {
    return sock && sock->open;
}

void sockg_close(SockgSocket *sock) {
    if (!sock) return;
    if (sock->open) sockg_close_raw(sock->handle);
    sock->handle = SOCKG_INVALID;
    sock->open = 0;
#ifdef _WIN32
    if (sock->winsock_started) {
        WSACleanup();
        sock->winsock_started = 0;
    }
#endif
}
