/* Console client. One thread prints server lines, the main thread reads the keyboard. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "line_buffer.h"
#include "net.h"
#include "protocol.h"

#ifdef _WIN32
#include <process.h>
#include <windows.h>
#else
#include <pthread.h>
#endif

#define IO_TIMEOUT_MS 5000

static net_socket sock = NET_INVALID;
static volatile int closing = 0;

static void receive_loop(void)
{
    line_buffer in;
    char line[LC_MAX_SERVER_LINE + 1];
    size_t len;

    lb_init(&in, LC_MAX_SERVER_LINE);
    for (;;) {
        net_pollfd p = { .fd = sock, .events = NET_POLLIN };
        size_t space;
        char *dst;
        int n;

        if (net_poll(&p, 1, 200) == 0) {
            continue;
        }
        dst = lb_reserve(&in, &space);
        n = net_recv(sock, dst, space);
        if (n == NET_WOULD_BLOCK) {
            continue;
        }
        if (n <= 0) {
            return;
        }
        lb_commit(&in, (size_t)n);
        for (lb_result r = lb_next(&in, line, &len); r != LB_NONE;
             r = lb_next(&in, line, &len)) {
            if (r == LB_LINE && lc_valid_text(line, len)) {
                puts(line);
            }
        }
        fflush(stdout);
    }
}

static void on_server_closed(void)
{
    puts("* disconnected from server");
    fflush(stdout);
    if (!closing) {
        _Exit(0);   /* the main thread may be blocked reading the keyboard */
    }
}

#ifdef _WIN32
static unsigned __stdcall receiver(void *unused)
{
    (void)unused;
    receive_loop();
    on_server_closed();
    return 0;
}
#else
static void *receiver(void *unused)
{
    (void)unused;
    receive_loop();
    on_server_closed();
    return NULL;
}
#endif

static int send_line(const char *text)
{
    char framed[LC_MAX_LINE + 2];
    int n = snprintf(framed, sizeof framed, "%s\n", text);

    return net_send_all(sock, framed, (size_t)n, IO_TIMEOUT_MS);
}

/* 0 = got a line, 1 = line too long, -1 = end of input. */
static int read_input(char *buf, size_t size)
{
    size_t len;

    if (fgets(buf, (int)size, stdin) == NULL) {
        return -1;
    }
    len = strcspn(buf, "\r\n");
    if (buf[len] == '\0' && !feof(stdin)) {
        int c;

        while ((c = getchar()) != '\n' && c != EOF) {
        }
        return 1;
    }
    buf[len] = '\0';
    return len > LC_MAX_LINE ? 1 : 0;
}

int main(int argc, char **argv)
{
    const char *host = LC_DEFAULT_HOST;
    const char *nick = NULL;
    long port = LC_DEFAULT_PORT;
    char input[LC_MAX_LINE + 3];
    int state;

    for (int i = 1; i < argc; i += 2) {
        if (i + 1 < argc && strcmp(argv[i], "--host") == 0) {
            host = argv[i + 1];
        } else if (i + 1 < argc && strcmp(argv[i], "--port") == 0 &&
                   lc_parse_number(argv[i + 1], 1, 65535, &port) == 0) {
            continue;
        } else if (i + 1 < argc && strcmp(argv[i], "--nick") == 0 &&
                   lc_valid_nick(argv[i + 1])) {
            nick = argv[i + 1];
        } else {
            fprintf(stderr, "usage: %s [--host NAME] [--port 1-65535] [--nick NAME]\n", argv[0]);
            return 2;
        }
    }
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    if (net_init() != 0) {
        fprintf(stderr, "error: could not start networking\n");
        return 1;
    }
    sock = net_connect(host, (uint16_t)port, IO_TIMEOUT_MS);
    if (sock == NET_INVALID) {
        fprintf(stderr, "error: cannot connect to %s:%ld (is the server running?)\n", host, port);
        net_cleanup();
        return 1;
    }
    if (nick != NULL) {
        snprintf(input, sizeof input, "/nick %s", nick);
        (void)send_line(input);
    }
#ifdef _WIN32
    HANDLE thread = (HANDLE)_beginthreadex(NULL, 0, receiver, NULL, 0, NULL);
    if (thread == NULL) {
#else
    pthread_t thread;
    if (pthread_create(&thread, NULL, receiver, NULL) != 0) {
#endif
        fprintf(stderr, "error: could not start receive thread\n");
        net_close(sock);
        net_cleanup();
        return 1;
    }
    while ((state = read_input(input, sizeof input)) >= 0) {
        if (state == 1) {
            puts("! line too long (max 512 bytes), not sent");
            continue;
        }
        if (strcmp(input, "/quit") == 0) {
            break;
        }
        if (send_line(input) != 0) {
            fprintf(stderr, "error: send failed\n");
            break;
        }
    }
    /* Half-close: the server finishes our lines, replies, then closes. */
    closing = 1;
    net_shutdown_send(sock);
#ifdef _WIN32
    WaitForSingleObject(thread, IO_TIMEOUT_MS);
    CloseHandle(thread);
#else
    pthread_join(thread, NULL);
#endif
    net_close(sock);
    net_cleanup();
    return 0;
}
