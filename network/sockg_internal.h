#ifndef SOCKG_INTERNAL_H
#define SOCKG_INTERNAL_H

/* Платформенные сокеты и внутренние утилиты sockg. */

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "network/sockg.h"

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

void sockg_write_error(char *err, size_t err_size, const char *text);
void sockg_close_raw(uintptr_t handle);
int sockg_set_nonblocking(uintptr_t handle);
int sockg_start_network(SockgSocket *sock, char *err, size_t err_size);

#endif /* SOCKG_INTERNAL_H */
