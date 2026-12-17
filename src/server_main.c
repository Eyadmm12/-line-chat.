#include <signal.h>
#include <stdio.h>
#include <string.h>

#include "net.h"
#include "protocol.h"
#include "server.h"

static volatile sig_atomic_t stop_requested = 0;

static void on_signal(int sig)
{
    (void)sig;
    stop_requested = 1;
}

static int usage(const char *program)
{
    fprintf(stderr, "usage: %s [--host ADDRESS] [--port 1-65535] [--max-clients 1-%d]\n",
            program, LC_MAX_CLIENTS_LIMIT);
    return 2;
}

int main(int argc, char **argv)
{
    server_config cfg;
    chat_server *server;
    long value;
    int status = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    server_default_config(&cfg);
    cfg.verbose = 1;
    for (int i = 1; i < argc; i += 2) {
        if (i + 1 >= argc) {
            return usage(argv[0]);
        }
        if (strcmp(argv[i], "--host") == 0) {
            cfg.host = argv[i + 1];
        } else if (strcmp(argv[i], "--port") == 0 &&
                   lc_parse_number(argv[i + 1], 1, 65535, &value) == 0) {
            cfg.port = (uint16_t)value;
        } else if (strcmp(argv[i], "--max-clients") == 0 &&
                   lc_parse_number(argv[i + 1], 1, LC_MAX_CLIENTS_LIMIT, &value) == 0) {
            cfg.max_clients = (size_t)value;
        } else {
            return usage(argv[0]);
        }
    }
    if (net_init() != 0) {
        fprintf(stderr, "error: could not start networking\n");
        return 1;
    }
    server = server_create(&cfg);
    if (server == NULL) {
        fprintf(stderr, "error: cannot listen on %s:%u (is the port in use?) code %d\n",
                cfg.host, (unsigned)cfg.port, net_last_error());
        net_cleanup();
        return 1;
    }
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    printf("chat server listening on %s:%u (Ctrl+C to stop)\n", cfg.host,
           (unsigned)server_port(server));
    while (!stop_requested) {
        if (server_run_once(server, 200) != 0) {
            fprintf(stderr, "error: poll failed, code %d\n", net_last_error());
            status = 1;
            break;
        }
    }
    server_destroy(server);
    net_cleanup();
    puts("server stopped");
    return status;
}
