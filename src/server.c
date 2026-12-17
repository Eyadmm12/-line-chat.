/* Connection management and the poll() event loop. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "server_internal.h"

#define ACCEPTS_PER_PASS 16

void server_default_config(server_config *cfg)
{
    cfg->host = LC_DEFAULT_HOST;
    cfg->port = LC_DEFAULT_PORT;
    cfg->max_clients = LC_DEFAULT_MAX_CLIENTS;
    cfg->out_capacity = LC_DEFAULT_OUT_CAPACITY;
    cfg->sndbuf = 0;
    cfg->verbose = 0;
}

chat_server *server_create(const server_config *cfg)
{
    chat_server *s;

    if (cfg == NULL || cfg->host == NULL || cfg->max_clients == 0 ||
        cfg->max_clients > LC_MAX_CLIENTS_LIMIT || cfg->out_capacity < LC_MIN_OUT_CAPACITY) {
        return NULL;
    }
    s = calloc(1, sizeof *s);
    if (s == NULL) {
        return NULL;
    }
    s->cfg = *cfg;
    s->listener = NET_INVALID;
    history_init(&s->past);
    s->clients = calloc(cfg->max_clients, sizeof *s->clients);
    s->fds = calloc(cfg->max_clients + 1, sizeof *s->fds);
    s->fd_slot = calloc(cfg->max_clients + 1, sizeof *s->fd_slot);
    if (s->clients != NULL) {
        for (size_t i = 0; i < cfg->max_clients; i++) {
            s->clients[i].sock = NET_INVALID;
        }
    }
    if (s->clients == NULL || s->fds == NULL || s->fd_slot == NULL ||
        nick_table_init(&s->nicks, cfg->max_clients) != 0) {
        server_destroy(s);
        return NULL;
    }
    s->listener = net_listen(cfg->host, cfg->port);
    if (s->listener == NET_INVALID) {
        server_destroy(s);
        return NULL;
    }
    return s;
}

uint16_t server_port(const chat_server *s)
{
    return net_local_port(s->listener);
}

server_stats server_get_stats(const chat_server *s)
{
    return s->stats;
}

/* Non-blocking: writes as much queued data as the socket accepts right now. */
static void flush_client(client *c)
{
    while (c->out.len > 0) {
        size_t n;
        const char *data = ring_peek(&c->out, &n);
        int sent = net_send(c->sock, data, n);

        if (sent > 0) {
            ring_consume(&c->out, (size_t)sent);
        } else {
            if (sent == NET_ERROR) {
                c->dead = 1;
            }
            return;
        }
    }
}

void server_send(chat_server *s, client *c, const char *line)
{
    char framed[LC_MAX_SERVER_LINE + 2];
    int n;

    if (c->sock == NET_INVALID || c->dead) {
        return;
    }
    n = snprintf(framed, sizeof framed, "%.*s\n", LC_MAX_SERVER_LINE, line);
    if (n <= 0) {
        return;
    }
    if (ring_push(&c->out, framed, (size_t)n) != 0) {
        flush_client(c);
        if (!c->dead && ring_push(&c->out, framed, (size_t)n) != 0) {
            c->dead = 1;              /* too slow: never stall everyone else */
            s->stats.slow_dropped++;
            if (s->cfg.verbose) {
                printf("dropping slow client %s\n", c->nick);
            }
        }
    }
}

void server_broadcast(chat_server *s, const char *line)
{
    for (size_t i = 0; i < s->cfg.max_clients; i++) {
        if (s->clients[i].nick[0] != '\0') {
            server_send(s, &s->clients[i], line);
        }
    }
}

static void close_client(chat_server *s, client *c)
{
    char line[LC_MAX_SERVER_LINE + 1] = "";

    if (c->nick[0] != '\0') {
        nick_table_remove(&s->nicks, c->nick);
        snprintf(line, sizeof line, "* %s left", c->nick);
        c->nick[0] = '\0';
    }
    net_close(c->sock);
    c->sock = NET_INVALID;
    ring_free(&c->out);
    s->stats.connected--;
    if (s->cfg.verbose) {
        printf("client disconnected (%u online)\n", (unsigned)s->stats.connected);
    }
    if (line[0] != '\0') {
        server_broadcast(s, line);
    }
}

static void accept_clients(chat_server *s)
{
    for (int k = 0; k < ACCEPTS_PER_PASS; k++) {
        net_socket sock = net_accept(s->listener);
        client *c = NULL;

        if (sock == NET_INVALID) {
            return;
        }
        for (size_t i = 0; i < s->cfg.max_clients && c == NULL; i++) {
            if (s->clients[i].sock == NET_INVALID) {
                c = &s->clients[i];
            }
        }
        if (c == NULL || ring_init(&c->out, s->cfg.out_capacity) != 0) {
            static const char full[] = "! server full, try again later\n";

            (void)net_send(sock, full, sizeof full - 1);
            net_close(sock);
            continue;
        }
        net_set_buffers(sock, s->cfg.sndbuf, 0);
        c->sock = sock;
        c->nick[0] = '\0';
        c->eof = 0;
        c->dead = 0;
        lb_init(&c->in, LC_MAX_LINE);
        s->stats.connected++;
        if (s->cfg.verbose) {
            printf("client connected (%u online)\n", (unsigned)s->stats.connected);
        }
        server_send(s, c, "* welcome! choose a nickname with /nick NAME");
    }
}

static void read_client(client *c)
{
    size_t space;
    char *dst = lb_reserve(&c->in, &space);
    int n;

    if (space == 0 || c->eof) {
        return;
    }
    n = net_recv(c->sock, dst, space);
    if (n > 0) {
        lb_commit(&c->in, (size_t)n);
    } else if (n == 0) {
        c->eof = 1;
    } else if (n == NET_ERROR) {
        c->dead = 1;
    }
}

/* Scheduler step: handle at most one buffered line for one client. */
static int process_one(void *context, size_t slot)
{
    chat_server *s = context;
    client *c = &s->clients[slot];
    char line[LC_MAX_LINE + 1];
    size_t len = 0;

    if (c->sock == NET_INVALID || c->dead) {
        return 0;
    }
    switch (lb_next(&c->in, line, &len)) {
    case LB_LINE:
        handle_line(s, c, line, len);
        return 1;
    case LB_TOO_LONG:
        server_send(s, c, "! line too long (max 512 bytes), discarded");
        return 1;
    case LB_NONE:
    default:
        return 0;
    }
}

int server_run_once(chat_server *s, int timeout_ms)
{
    size_t count = 1;
    int ready;

    s->fds[0].fd = s->listener;
    s->fds[0].events = NET_POLLIN;
    s->fds[0].revents = 0;
    for (size_t i = 0; i < s->cfg.max_clients; i++) {
        client *c = &s->clients[i];
        short events = 0;
        size_t space;

        if (c->sock == NET_INVALID) {
            continue;
        }
        (void)lb_reserve(&c->in, &space);
        if (!c->eof && space > 0) {
            events |= NET_POLLIN;    /* a full buffer applies TCP back-pressure */
        }
        if (c->out.len > 0) {
            events |= NET_POLLOUT;
        }
        if (lb_pending(&c->in) || c->eof || c->dead) {
            timeout_ms = 0;          /* work is already waiting */
        }
        s->fds[count].fd = c->sock;
        s->fds[count].events = events;
        s->fds[count].revents = 0;
        s->fd_slot[count] = i;
        count++;
    }

    ready = net_poll(s->fds, count, timeout_ms);
    if (ready < 0) {
        return -1;
    }
    for (size_t k = 1; k < count; k++) {
        client *c = &s->clients[s->fd_slot[k]];

        if (s->fds[k].revents & (NET_POLLIN | POLLHUP | POLLERR)) {
            read_client(c);
        }
    }
    if (s->fds[0].revents & NET_POLLIN) {
        accept_clients(s);
    }
    rr_run(&s->rr, s->cfg.max_clients, LC_LINES_PER_TURN, process_one, s);

    for (size_t i = 0; i < s->cfg.max_clients; i++) {
        if (s->clients[i].sock != NET_INVALID && !s->clients[i].dead) {
            flush_client(&s->clients[i]);
        }
    }
    for (size_t i = 0; i < s->cfg.max_clients; i++) {
        client *c = &s->clients[i];

        if (c->sock != NET_INVALID && (c->dead || (c->eof && !lb_pending(&c->in)))) {
            close_client(s, c);
        }
    }
    return 0;
}

void server_destroy(chat_server *s)
{
    if (s == NULL) {
        return;
    }
    if (s->clients != NULL) {
        for (size_t i = 0; i < s->cfg.max_clients; i++) {
            client *c = &s->clients[i];

            if (c->sock != NET_INVALID) {
                server_send(s, c, "* server shutting down");
                flush_client(c);
                net_close(c->sock);
                ring_free(&c->out);
            }
        }
    }
    net_close(s->listener);
    nick_table_free(&s->nicks);
    free(s->clients);
    free(s->fds);
    free(s->fd_slot);
    free(s);
}
