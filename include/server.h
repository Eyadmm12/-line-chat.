/* Chat server: one thread, poll-based, never blocks on a client. */
#ifndef LC_SERVER_H
#define LC_SERVER_H

#include <stddef.h>
#include <stdint.h>

#define LC_DEFAULT_MAX_CLIENTS 64
#define LC_MAX_CLIENTS_LIMIT 256
#define LC_DEFAULT_OUT_CAPACITY (128u * 1024u)
#define LC_MIN_OUT_CAPACITY (16u * 1024u)
#define LC_LINES_PER_TURN 4

typedef struct {
    const char *host;
    uint16_t port;          /* 0 = any free port */
    size_t max_clients;
    size_t out_capacity;    /* queued bytes allowed before a slow client is dropped */
    int sndbuf;             /* kernel send buffer; 0 = system default */
    int verbose;            /* log connections to stdout */
} server_config;

typedef struct {
    size_t connected;
    size_t messages;
    size_t slow_dropped;
} server_stats;

typedef struct chat_server chat_server;

void server_default_config(server_config *cfg);
chat_server *server_create(const server_config *cfg);   /* NULL on failure */
uint16_t server_port(const chat_server *s);
/* One event-loop iteration. Returns 0, or -1 if poll failed. */
int server_run_once(chat_server *s, int timeout_ms);
server_stats server_get_stats(const chat_server *s);
void server_destroy(chat_server *s);   /* notifies clients, closes, frees */

#endif
