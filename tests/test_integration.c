/* Integration and network tests: a real server and real sockets on loopback.
   The test pumps the server itself, so no threads or sleeps are needed. */
#include <string.h>

#include "line_buffer.h"
#include "net.h"
#include "protocol.h"
#include "server.h"
#include "test_util.h"

#define MANY 30

typedef struct {
    net_socket s;
    line_buffer in;
    char last[LC_MAX_SERVER_LINE + 1];
    int closed;
} peer;

static chat_server *server;

static void start(size_t max_clients, size_t out_capacity, int sndbuf)
{
    server_config cfg;

    server_default_config(&cfg);
    cfg.port = 0;
    cfg.max_clients = max_clients;
    cfg.out_capacity = out_capacity;
    cfg.sndbuf = sndbuf;
    server = server_create(&cfg);
    CHECK(server != NULL);
}

static void stop(void)
{
    server_destroy(server);
    server = NULL;
}

static void pump(int times)
{
    for (int i = 0; i < times; i++) {
        CHECK(server_run_once(server, 1) == 0);
    }
}

/* Next line from the server, or 0 if none arrives. */
static int next_line(peer *p)
{
    size_t len;

    for (int i = 0; i < 400; i++) {
        size_t space;
        char *dst;
        int n;

        if (lb_next(&p->in, p->last, &len) == LB_LINE) {
            return 1;
        }
        if (server != NULL) {
            server_run_once(server, 1);
        }
        dst = lb_reserve(&p->in, &space);
        n = net_recv(p->s, dst, space);
        if (n > 0) {
            lb_commit(&p->in, (size_t)n);
        } else if (n == 0 || n == NET_ERROR) {
            p->closed = 1;
            return 0;
        }
    }
    return 0;
}

/* Reads (and consumes) lines until one contains text. */
static int expect(peer *p, const char *text)
{
    while (next_line(p)) {
        if (strstr(p->last, text) != NULL) {
            return 1;
        }
    }
    return 0;
}

static void open_peer(peer *p)
{
    p->s = net_connect("127.0.0.1", server_port(server), 2000);
    p->closed = 0;
    p->last[0] = '\0';
    lb_init(&p->in, LC_MAX_SERVER_LINE);
    CHECK(p->s != NET_INVALID);
    pump(2);
}

static void say_bytes(peer *p, const char *bytes, size_t n)
{
    CHECK(net_send_all(p->s, bytes, n, 2000) == 0);
    pump(2);
}

static void say(peer *p, const char *text)
{
    say_bytes(p, text, strlen(text));
}

static void join(peer *p, const char *nick)
{
    char line[64];

    open_peer(p);
    snprintf(line, sizeof line, "/nick %s\n", nick);
    say(p, line);
    snprintf(line, sizeof line, "* %s joined", nick);
    CHECK(expect(p, line));
}

static void join_and_broadcast(void)
{
    peer a, b, lurker;

    start(8, LC_DEFAULT_OUT_CAPACITY, 0);
    join(&a, "alice");
    join(&b, "bob");
    open_peer(&lurker);
    CHECK(expect(&lurker, "welcome"));
    say(&a, "hello room\n");
    CHECK(expect(&a, "<alice> hello room"));
    CHECK(expect(&b, "<alice> hello room"));
    CHECK(!expect(&lurker, "hello room"));
    CHECK(server_get_stats(server).messages == 1);
    net_close(a.s);
    net_close(b.s);
    net_close(lurker.s);
    stop();
}

static void identity_rules(void)
{
    peer a, b;

    start(8, LC_DEFAULT_OUT_CAPACITY, 0);
    join(&a, "alice");
    open_peer(&b);
    say(&b, "hi\n");
    CHECK(expect(&b, "choose a nickname first"));
    say(&b, "/nick ALICE\n");
    CHECK(expect(&b, "already in use"));
    say(&b, "/nick bad name\n");
    CHECK(expect(&b, "invalid nickname"));
    say(&b, "/nick bob\n");
    CHECK(expect(&b, "* bob joined"));
    say(&b, "/nick robert\n");
    CHECK(expect(&a, "* bob is now robert"));
    say(&a, "/who\n");
    CHECK(expect(&a, "users online"));
    CHECK(expect(&a, "*   robert"));
    net_close(a.s);
    net_close(b.s);
    stop();
}

static void partial_and_batched_lines(void)
{
    peer a;
    const char *msg = "one byte at a time\n";

    start(4, LC_DEFAULT_OUT_CAPACITY, 0);
    join(&a, "alice");
    for (size_t i = 0; msg[i] != '\0'; i++) {
        say_bytes(&a, msg + i, 1);
    }
    CHECK(expect(&a, "<alice> one byte at a time"));
    say(&a, "first\r\nsecond\nthi");
    CHECK(expect(&a, "<alice> first"));
    CHECK(expect(&a, "<alice> second"));
    say(&a, "rd\n");
    CHECK(expect(&a, "<alice> third"));
    net_close(a.s);
    stop();
}

static void invalid_input(void)
{
    peer a;
    char big[1500];

    start(4, LC_DEFAULT_OUT_CAPACITY, 0);
    join(&a, "alice");
    memset(big, 'x', sizeof big);
    say_bytes(&a, big, sizeof big);
    CHECK(expect(&a, "line too long"));
    say(&a, "\nafter\n");
    CHECK(expect(&a, "<alice> after"));
    say(&a, "esc\x1b[2J\n");
    CHECK(expect(&a, "control characters"));
    say_bytes(&a, "nul\0byte\n", 9);
    CHECK(expect(&a, "control characters"));
    say(&a, "/dance\n");
    CHECK(expect(&a, "unknown command"));
    CHECK(server_get_stats(server).messages == 1);
    net_close(a.s);
    stop();
}

static void disconnects(void)
{
    peer a, b, c;

    start(8, LC_DEFAULT_OUT_CAPACITY, 0);
    join(&a, "alice");
    join(&b, "bob");
    join(&c, "carol");
    say(&b, "/quit\nignored\n");
    CHECK(expect(&b, "goodbye"));
    CHECK(expect(&a, "* bob left"));
    net_close(c.s);                       /* vanishes without /quit */
    CHECK(expect(&a, "* carol left"));
    CHECK(server_get_stats(server).connected == 1);
    join(&c, "carol");                    /* the name is free again */
    net_close(a.s);
    net_close(b.s);
    net_close(c.s);
    stop();
}

static void half_close_delivers_queued_lines(void)
{
    peer a, b;
    char batch[256] = "";
    char want[32];

    start(4, LC_DEFAULT_OUT_CAPACITY, 0);
    join(&a, "alice");
    join(&b, "bob");
    for (int i = 0; i < 12; i++) {        /* more than one round-robin turn */
        snprintf(batch + strlen(batch), sizeof batch - strlen(batch), "n%d\n", i);
    }
    CHECK(net_send_all(a.s, batch, strlen(batch), 2000) == 0);
    net_shutdown_send(a.s);
    for (int i = 0; i < 12; i++) {
        snprintf(want, sizeof want, "<alice> n%d", i);
        CHECK(expect(&b, want));
    }
    CHECK(expect(&b, "* alice left"));
    net_close(a.s);
    net_close(b.s);
    stop();
}

static void history_on_join(void)
{
    peer a, b;
    char line[32];
    int count = 0;

    start(4, LC_DEFAULT_OUT_CAPACITY, 0);
    join(&a, "alice");
    for (int i = 0; i < 25; i++) {
        snprintf(line, sizeof line, "msg%d\n", i);
        say(&a, line);
        CHECK(expect(&a, "<alice> msg"));
    }
    open_peer(&b);
    say(&b, "/nick bob\n");
    CHECK(expect(&b, "welcome"));
    while (next_line(&b) && strstr(b.last, "joined") == NULL) {
        if (count == 0) {
            CHECK(strcmp(b.last, "<alice> msg5") == 0);
        }
        count++;
    }
    CHECK(count == 20);
    net_close(a.s);
    net_close(b.s);
    stop();
}

static void many_clients(void)
{
    static peer p[MANY];
    char nick[16];

    start(MANY, LC_DEFAULT_OUT_CAPACITY, 0);
    for (int i = 0; i < MANY; i++) {
        snprintf(nick, sizeof nick, "u%d", i);
        join(&p[i], nick);
    }
    say(&p[0], "to everyone\n");
    for (int i = 0; i < MANY; i++) {
        CHECK(expect(&p[i], "<u0> to everyone"));
    }
    CHECK(server_get_stats(server).connected == MANY);
    for (int i = 0; i < MANY; i++) {
        net_close(p[i].s);
    }
    stop();
}

static void server_full(void)
{
    peer a, b;

    start(1, LC_DEFAULT_OUT_CAPACITY, 0);
    join(&a, "alice");
    open_peer(&b);
    CHECK(expect(&b, "server full"));
    CHECK(!next_line(&b) && b.closed);
    CHECK(server_get_stats(server).connected == 1);
    net_close(a.s);
    net_close(b.s);
    stop();
}

static void fairness_under_flood(void)
{
    peer a, b, watch;
    static char flood[1200];
    size_t used = 0;
    int from_a = 0;

    start(4, LC_DEFAULT_OUT_CAPACITY, 0);
    join(&a, "flooder");
    join(&b, "quiet");
    join(&watch, "watch");
    for (int i = 0; i < 100; i++) {
        used += (size_t)snprintf(flood + used, sizeof flood - used, "f%d\n", i);
    }
    CHECK(net_send_all(a.s, flood, used, 2000) == 0);
    CHECK(net_send_all(b.s, "me too\n", 7, 2000) == 0);
    while (next_line(&watch) && strstr(watch.last, "<quiet>") == NULL) {
        if (strstr(watch.last, "<flooder>") != NULL) {
            from_a++;
        }
    }
    CHECK(strstr(watch.last, "<quiet> me too") != NULL);
    CHECK(from_a <= 2 * LC_LINES_PER_TURN);
    CHECK(expect(&watch, "<flooder> f99"));
    net_close(a.s);
    net_close(b.s);
    net_close(watch.s);
    stop();
}

static void slow_client_is_dropped(void)
{
    peer fast, slow;
    char line[502];
    int i;

    start(4, LC_MIN_OUT_CAPACITY, 4096);
    join(&fast, "fast");
    join(&slow, "slow");                  /* never reads again */
    net_set_buffers(slow.s, 0, 4096);
    memset(line, 'z', 500);
    line[500] = '\n';
    line[501] = '\0';
    for (i = 0; i < 20000 && server_get_stats(server).slow_dropped == 0; i++) {
        say(&fast, line);
        CHECK(expect(&fast, "<fast> zzz"));
    }
    CHECK(server_get_stats(server).slow_dropped == 1);
    say(&fast, "still alive\n");
    CHECK(expect(&fast, "<fast> still alive"));
    CHECK(server_get_stats(server).connected == 1);
    net_close(fast.s);
    net_close(slow.s);
    stop();
}

static void errors_and_shutdown(void)
{
    server_config cfg;
    peer a;
    uint16_t port;

    start(4, LC_DEFAULT_OUT_CAPACITY, 0);
    server_default_config(&cfg);
    cfg.port = port = server_port(server);
    CHECK(server_create(&cfg) == NULL);    /* port already in use */
    cfg.port = 0;
    cfg.max_clients = 0;
    CHECK(server_create(&cfg) == NULL);
    join(&a, "alice");
    stop();
    CHECK(expect(&a, "server shutting down"));
    CHECK(!next_line(&a) && a.closed);
    net_close(a.s);
    CHECK(net_connect("127.0.0.1", port, 500) == NET_INVALID);
}

int main(void)
{
    if (net_init() != 0) {
        return 1;
    }
    RUN(join_and_broadcast, "Join, then broadcast to all named clients",
        "Primary requirement", "All named clients get the line; unnamed do not");
    RUN(identity_rules, "Nickname required, unique, renamable; /who",
        "User identification", "Invalid or duplicate names refused");
    RUN(partial_and_batched_lines, "Byte-by-byte and batched sends",
        "recv() does not preserve lines", "Each line delivered once, intact");
    RUN(invalid_input, "Over-long, control, NUL and unknown-command input",
        "Robustness and safety", "Error reply; connection keeps working");
    RUN(disconnects, "/quit and abrupt close", "Resources and names must be released",
        "Others told; name reusable");
    RUN(half_close_delivers_queued_lines, "12 lines followed by immediate end of stream",
        "Queued work must not be lost", "All 12 delivered, then 'left'");
    RUN(history_on_join, "Replay after 25 messages", "Bounded history",
        "Newest 20 replayed in order");
    RUN(many_clients, "30 simultaneous clients", "Concurrency through poll",
        "All 30 receive the message");
    RUN(server_full, "One client over the limit", "Capacity must be enforced",
        "Notice sent, then closed");
    RUN(fairness_under_flood, "100-line flood beside one quiet client",
        "Round-robin fairness", "Quiet line is not stuck behind the flood");
    RUN(slow_client_is_dropped, "A client that stops reading",
        "Server must never block on a slow client", "Slow one dropped; others unaffected");
    RUN(errors_and_shutdown, "Port in use, bad config, shutdown, refused connect",
        "Error handling and cleanup", "Failures reported; clients notified");
    net_cleanup();
    return total_failed ? 1 : 0;
}
