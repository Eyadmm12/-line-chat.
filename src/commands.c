/* Message handling: commands and chat lines. */
#include <stdio.h>
#include <string.h>

#include "server_internal.h"

static void set_nick(chat_server *s, client *c, const char *name)
{
    char line[LC_MAX_SERVER_LINE + 1];
    char old[LC_MAX_NICK + 1];
    int slot = (int)(c - s->clients);
    int owner;

    if (!lc_valid_nick(name)) {
        server_send(s, c, "! invalid nickname: use 1-16 letters, digits, '_' or '-'");
        return;
    }
    owner = nick_table_find(&s->nicks, name);
    if (owner >= 0 && owner != slot) {
        server_send(s, c, "! that nickname is already in use");
        return;
    }
    snprintf(old, sizeof old, "%s", c->nick);
    if (old[0] != '\0') {
        nick_table_remove(&s->nicks, old);
    }
    if (nick_table_add(&s->nicks, name, slot) != 0) {
        server_send(s, c, "! could not register that nickname");
        c->nick[0] = '\0';
        return;
    }
    snprintf(c->nick, sizeof c->nick, "%s", name);

    if (old[0] == '\0') {
        for (size_t i = 0; history_get(&s->past, i) != NULL; i++) {
            server_send(s, c, history_get(&s->past, i));
        }
        snprintf(line, sizeof line, "* %s joined", c->nick);
    } else {
        snprintf(line, sizeof line, "* %s is now %s", old, c->nick);
    }
    server_broadcast(s, line);
}

static void list_users(chat_server *s, client *c)
{
    char line[LC_MAX_SERVER_LINE + 1];

    server_send(s, c, "* users online:");
    for (size_t i = 0; i < s->cfg.max_clients; i++) {
        const client *other = &s->clients[i];

        if (other->sock != NET_INVALID && !other->dead && other->nick[0] != '\0') {
            snprintf(line, sizeof line, "*   %s", other->nick);
            server_send(s, c, line);
        }
    }
}

static void show_stats(chat_server *s, client *c)
{
    char line[LC_MAX_SERVER_LINE + 1];

    snprintf(line, sizeof line, "* connected=%u messages=%u slow_dropped=%u",
             (unsigned)s->stats.connected, (unsigned)s->stats.messages,
             (unsigned)s->stats.slow_dropped);
    server_send(s, c, line);
}

void handle_line(chat_server *s, client *c, const char *line, size_t len)
{
    char out[LC_MAX_SERVER_LINE + 1];

    if (len == 0) {
        return;
    }
    if (!lc_valid_text(line, len)) {
        server_send(s, c, "! line rejected: control characters are not allowed");
        return;
    }
    if (line[0] == '/') {
        if (strncmp(line, "/nick ", 6) == 0) {
            set_nick(s, c, line + 6);
        } else if (strcmp(line, "/who") == 0) {
            list_users(s, c);
        } else if (strcmp(line, "/stats") == 0) {
            show_stats(s, c);
        } else if (strcmp(line, "/help") == 0) {
            server_send(s, c, "* commands: /nick NAME, /who, /stats, /help, /quit");
        } else if (strcmp(line, "/quit") == 0) {
            server_send(s, c, "* goodbye");
            c->eof = 1;
            c->in.len = 0;   /* ignore anything sent after /quit */
        } else {
            server_send(s, c, "! unknown command, try /help");
        }
        return;
    }
    if (c->nick[0] == '\0') {
        server_send(s, c, "! choose a nickname first: /nick NAME");
        return;
    }
    snprintf(out, sizeof out, "<%s> %s", c->nick, line);
    s->stats.messages++;
    history_add(&s->past, out);
    server_broadcast(s, out);
}
