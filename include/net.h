/* Small portability layer over Winsock2 (Windows) and BSD sockets (Linux). */
#ifndef LC_NET_H
#define LC_NET_H

#include <stddef.h>
#include <stdint.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET net_socket;
typedef WSAPOLLFD net_pollfd;
#define NET_INVALID INVALID_SOCKET
#define NET_POLLIN POLLRDNORM
#define NET_POLLOUT POLLWRNORM
#else
#include <poll.h>
typedef int net_socket;
typedef struct pollfd net_pollfd;
#define NET_INVALID (-1)
#define NET_POLLIN POLLIN
#define NET_POLLOUT POLLOUT
#endif

#define NET_WOULD_BLOCK (-2)
#define NET_ERROR (-1)

int  net_init(void);                      /* 0 on success */
void net_cleanup(void);
int  net_last_error(void);
void net_close(net_socket s);
int  net_set_nonblocking(net_socket s);
int  net_poll(net_pollfd *fds, size_t count, int timeout_ms);
/* Listen on host:port. Port 0 picks a free port. */
net_socket net_listen(const char *host, uint16_t port);
uint16_t net_local_port(net_socket s);
net_socket net_accept(net_socket listener);
/* Connect with a timeout; the returned socket is non-blocking. */
net_socket net_connect(const char *host, uint16_t port, int timeout_ms);
/* Each returns a byte count, NET_WOULD_BLOCK or NET_ERROR. recv returns 0 on EOF. */
int  net_recv(net_socket s, char *buf, size_t len);
int  net_send(net_socket s, const char *buf, size_t len);
/* Sends every byte, coping with partial sends. 0 on success, -1 on error/timeout. */
int  net_send_all(net_socket s, const char *buf, size_t len, int timeout_ms);
void net_shutdown_send(net_socket s);
void net_set_buffers(net_socket s, int sndbuf, int rcvbuf); /* 0 = leave default */

#endif
