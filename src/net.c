#include "net.h"

#include <stdio.h>
#include <string.h>

#ifndef _WIN32
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#define SEND_FLAGS MSG_NOSIGNAL
typedef size_t io_len;
#else
#define SEND_FLAGS 0
typedef int io_len;
#endif

int net_init(void)
{
#ifdef _WIN32
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0 ? 0 : -1;
#else
    return 0;
#endif
}

void net_cleanup(void)
{
#ifdef _WIN32
    WSACleanup();
#endif
}

int net_last_error(void)
{
#ifdef _WIN32
    return WSAGetLastError();
#else
    return errno;
#endif
}

static int would_block(void)
{
#ifdef _WIN32
    return WSAGetLastError() == WSAEWOULDBLOCK;
#else
    return errno == EWOULDBLOCK || errno == EAGAIN || errno == EINTR;
#endif
}

static int connect_in_progress(void)
{
#ifdef _WIN32
    return WSAGetLastError() == WSAEWOULDBLOCK;
#else
    return errno == EINPROGRESS;
#endif
}

void net_close(net_socket s)
{
    if (s == NET_INVALID) {
        return;
    }
#ifdef _WIN32
    closesocket(s);
#else
    close(s);
#endif
}

int net_set_nonblocking(net_socket s)
{
#ifdef _WIN32
    u_long on = 1;
    return ioctlsocket(s, (long)FIONBIO, &on) == 0 ? 0 : -1;
#else
    int flags = fcntl(s, F_GETFL, 0);
    return (flags >= 0 && fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0) ? 0 : -1;
#endif
}

int net_poll(net_pollfd *fds, size_t count, int timeout_ms)
{
#ifdef _WIN32
    return WSAPoll(fds, (ULONG)count, timeout_ms);
#else
    int rc = poll(fds, (nfds_t)count, timeout_ms);
    return (rc < 0 && errno == EINTR) ? 0 : rc;
#endif
}

static struct addrinfo *resolve(const char *host, uint16_t port)
{
    struct addrinfo hints;
    struct addrinfo *result = NULL;
    char service[8];

    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    snprintf(service, sizeof service, "%u", (unsigned)port);
    return getaddrinfo(host, service, &hints, &result) == 0 ? result : NULL;
}

net_socket net_listen(const char *host, uint16_t port)
{
    struct addrinfo *ai = resolve(host, port);
    net_socket s;
    int on = 1;

    if (ai == NULL) {
        return NET_INVALID;
    }
    s = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
    if (s != NET_INVALID) {
#ifdef _WIN32
        /* Stops another process from stealing the port. */
        setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&on, sizeof on);
#else
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
#endif
        if (bind(s, ai->ai_addr, (socklen_t)ai->ai_addrlen) != 0 || listen(s, 64) != 0 ||
            net_set_nonblocking(s) != 0) {
            net_close(s);
            s = NET_INVALID;
        }
    }
    freeaddrinfo(ai);
    return s;
}

uint16_t net_local_port(net_socket s)
{
    struct sockaddr_in addr;
    socklen_t len = sizeof addr;

    if (getsockname(s, (struct sockaddr *)&addr, &len) != 0) {
        return 0;
    }
    return ntohs(addr.sin_port);
}

net_socket net_accept(net_socket listener)
{
    net_socket s = accept(listener, NULL, NULL);

    if (s != NET_INVALID && net_set_nonblocking(s) != 0) {
        net_close(s);
        return NET_INVALID;
    }
    return s;
}

net_socket net_connect(const char *host, uint16_t port, int timeout_ms)
{
    struct addrinfo *ai = resolve(host, port);
    net_socket s;
    int ok = 0;

    if (ai == NULL) {
        return NET_INVALID;
    }
    s = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
    if (s != NET_INVALID && net_set_nonblocking(s) == 0) {
        if (connect(s, ai->ai_addr, (socklen_t)ai->ai_addrlen) == 0) {
            ok = 1;
        } else if (connect_in_progress()) {
            net_pollfd p = { .fd = s, .events = NET_POLLOUT };
            int err = 0;
            socklen_t len = sizeof err;

            if (net_poll(&p, 1, timeout_ms) == 1 &&
                getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&err, &len) == 0) {
                ok = err == 0 && (p.revents & NET_POLLOUT) != 0;
            }
        }
    }
    freeaddrinfo(ai);
    if (!ok) {
        net_close(s);
        return NET_INVALID;
    }
    return s;
}

int net_recv(net_socket s, char *buf, size_t len)
{
    int n = (int)recv(s, buf, (io_len)len, 0);

    if (n >= 0) {
        return n;
    }
    return would_block() ? NET_WOULD_BLOCK : NET_ERROR;
}

int net_send(net_socket s, const char *buf, size_t len)
{
    int n = (int)send(s, buf, (io_len)len, SEND_FLAGS);

    if (n >= 0) {
        return n;
    }
    return would_block() ? NET_WOULD_BLOCK : NET_ERROR;
}

int net_send_all(net_socket s, const char *buf, size_t len, int timeout_ms)
{
    size_t done = 0;

    while (done < len) {
        int n = net_send(s, buf + done, len - done);

        if (n > 0) {
            done += (size_t)n;
        } else if (n == NET_WOULD_BLOCK) {
            net_pollfd p = { .fd = s, .events = NET_POLLOUT };

            if (net_poll(&p, 1, timeout_ms) <= 0) {
                return -1;
            }
        } else {
            return -1;
        }
    }
    return 0;
}

void net_shutdown_send(net_socket s)
{
#ifdef _WIN32
    shutdown(s, SD_SEND);
#else
    shutdown(s, SHUT_WR);
#endif
}

void net_set_buffers(net_socket s, int sndbuf, int rcvbuf)
{
    if (sndbuf > 0) {
        setsockopt(s, SOL_SOCKET, SO_SNDBUF, (const char *)&sndbuf, sizeof sndbuf);
    }
    if (rcvbuf > 0) {
        setsockopt(s, SOL_SOCKET, SO_RCVBUF, (const char *)&rcvbuf, sizeof rcvbuf);
    }
}
