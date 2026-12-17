/* State shared between connection handling and message handling. */
#ifndef LC_SERVER_INTERNAL_H
#define LC_SERVER_INTERNAL_H

#include "history.h"
#include "line_buffer.h"
#include "net.h"
#include "nick_table.h"
#include "ring_buffer.h"
#include "scheduler.h"
#include "server.h"

typedef struct {
    net_socket sock;                 /* NET_INVALID = free slot */
    char nick[LC_MAX_NICK + 1];      /* empty until /nick succeeds */
    line_buffer in;
    ring_buffer out;
    int eof;                         /* peer finished sending */
    int dead;                        /* close at the end of this iteration */
} client;

struct chat_server {
    server_config cfg;
    net_socket listener;
    client *clients;                 /* cfg.max_clients entries */
    net_pollfd *fds;                 /* cfg.max_clients + 1 entries */
    size_t *fd_slot;
    nick_table nicks;
    history past;
    rr_scheduler rr;
    server_stats stats;
};

void server_send(chat_server *s, client *c, const char *line);
void server_broadcast(chat_server *s, const char *line);
void handle_line(chat_server *s, client *c, const char *line, size_t len);

#endif
