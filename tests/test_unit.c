/* Unit tests: protocol rules, framing and the data-structure algorithms. */
#include <string.h>

#include "history.h"
#include "line_buffer.h"
#include "nick_table.h"
#include "protocol.h"
#include "ring_buffer.h"
#include "scheduler.h"
#include "test_util.h"

static void feed(line_buffer *lb, const char *bytes, size_t n)
{
    size_t space;
    char *dst = lb_reserve(lb, &space);

    if (n > space) {
        n = space;
    }
    memcpy(dst, bytes, n);
    lb_commit(lb, n);
}

static void protocol_nick_rules(void)
{
    CHECK(lc_valid_nick("a"));
    CHECK(lc_valid_nick("Abc_123-xyz45678"));
    CHECK(!lc_valid_nick(""));
    CHECK(!lc_valid_nick("Abc_123-xyz456789"));
    CHECK(!lc_valid_nick("two words"));
    CHECK(!lc_valid_nick("*admin"));
}

static void protocol_text_and_numbers(void)
{
    long v = 0;

    CHECK(lc_valid_text("hi\tthere \xc3\xa9", 11));
    CHECK(!lc_valid_text("a\x1b[2J", 5));
    CHECK(!lc_valid_text("a\0b", 3));
    CHECK(lc_parse_number("65535", 1, 65535, &v) == 0 && v == 65535);
    CHECK(lc_parse_number("0", 1, 65535, &v) != 0);
    CHECK(lc_parse_number("12x", 1, 65535, &v) != 0);
    CHECK(lc_parse_number("", 1, 65535, &v) != 0);
    CHECK(lc_parse_number("99999999999999999999", 1, 65535, &v) != 0);
}

static void framing_split_and_joined(void)
{
    line_buffer lb;
    char out[9];
    size_t n;

    lb_init(&lb, 8);
    feed(&lb, "hel", 3);
    CHECK(lb_next(&lb, out, &n) == LB_NONE);
    feed(&lb, "lo\r\nbye\n\nx", 10);
    CHECK(lb_next(&lb, out, &n) == LB_LINE && strcmp(out, "hello") == 0 && n == 5);
    CHECK(lb_next(&lb, out, &n) == LB_LINE && strcmp(out, "bye") == 0);
    CHECK(lb_next(&lb, out, &n) == LB_LINE && n == 0);
    CHECK(lb_next(&lb, out, &n) == LB_NONE && !lb_pending(&lb));
}

static void framing_length_boundaries(void)
{
    line_buffer lb;
    char out[9];
    size_t n;

    lb_init(&lb, 8);
    feed(&lb, "12345678\r", 9);              /* exactly max, LF still to come */
    CHECK(lb_next(&lb, out, &n) == LB_NONE);
    feed(&lb, "\n", 1);
    CHECK(lb_next(&lb, out, &n) == LB_LINE && n == 8);
    feed(&lb, "123456789\nok\n", 13);        /* max + 1 */
    CHECK(lb_next(&lb, out, &n) == LB_TOO_LONG);
    CHECK(lb_next(&lb, out, &n) == LB_LINE && strcmp(out, "ok") == 0);
}

static void framing_overlong_without_newline(void)
{
    line_buffer lb;
    char out[9];
    size_t n;

    lb_init(&lb, 8);
    feed(&lb, "aaaaaaaaaaaaaaaaaaaa", 20);
    CHECK(lb_next(&lb, out, &n) == LB_TOO_LONG);
    feed(&lb, "still the same line", 19);
    CHECK(lb_next(&lb, out, &n) == LB_NONE);  /* reported only once */
    feed(&lb, "tail\nnext\n", 10);
    CHECK(lb_next(&lb, out, &n) == LB_LINE && strcmp(out, "next") == 0);
}

static void ring_wraps_and_rejects_overflow(void)
{
    ring_buffer r;
    const char *p;
    size_t n;

    CHECK(ring_init(&r, 8) == 0);
    CHECK(ring_push(&r, "abcdef", 6) == 0);
    ring_consume(&r, 4);
    CHECK(ring_push(&r, "ghijkl", 6) == 0);   /* wraps; now exactly full */
    CHECK(ring_push(&r, "z", 1) != 0 && r.len == 8);
    p = ring_peek(&r, &n);
    CHECK(n == 4 && memcmp(p, "efgh", 4) == 0);
    ring_consume(&r, n);
    p = ring_peek(&r, &n);
    CHECK(n == 4 && memcmp(p, "ijkl", 4) == 0);
    ring_consume(&r, 100);
    CHECK(r.len == 0);
    ring_free(&r);
    CHECK(ring_init(&r, 0) != 0);
}

static void history_keeps_newest(void)
{
    static history h;
    char line[16];

    history_init(&h);
    CHECK(history_get(&h, 0) == NULL);
    for (int i = 0; i < LC_HISTORY_SIZE + 5; i++) {
        snprintf(line, sizeof line, "m%d", i);
        history_add(&h, line);
    }
    CHECK(strcmp(history_get(&h, 0), "m5") == 0);
    CHECK(strcmp(history_get(&h, LC_HISTORY_SIZE - 1), "m24") == 0);
    CHECK(history_get(&h, LC_HISTORY_SIZE) == NULL);
}

static void hash_add_find_case(void)
{
    nick_table t;

    CHECK(nick_table_init(&t, 4) == 0);
    CHECK(nick_table_add(&t, "Alice", 3) == 0);
    CHECK(nick_table_find(&t, "aLICE") == 3);
    CHECK(nick_table_add(&t, "ALICE", 4) != 0);
    CHECK(nick_table_add(&t, "bad name", 1) != 0);
    CHECK(nick_table_find(&t, "bob") == -1);
    CHECK(nick_table_remove(&t, "alice") == 0);
    CHECK(nick_table_remove(&t, "alice") != 0);
    nick_table_free(&t);
}

static void hash_delete_keeps_chains(void)
{
    nick_table t;
    char name[16];

    CHECK(nick_table_init(&t, 100) == 0);
    for (int i = 0; i < 200; i++) {
        snprintf(name, sizeof name, "user%d", i);
        CHECK(nick_table_add(&t, name, i) == 0);
    }
    for (int i = 0; i < 200; i += 3) {
        snprintf(name, sizeof name, "user%d", i);
        CHECK(nick_table_remove(&t, name) == 0);
    }
    for (int i = 0; i < 200; i++) {
        snprintf(name, sizeof name, "user%d", i);
        CHECK(nick_table_find(&t, name) == (i % 3 == 0 ? -1 : i));
    }
    nick_table_free(&t);
}

static int work[3];
static char order[32];

static int step(void *context, size_t slot)
{
    size_t *n = context;

    if (work[slot] == 0) {
        return 0;
    }
    work[slot]--;
    order[(*n)++] = (char)('A' + slot);
    return 1;
}

static void round_robin_budget_and_rotation(void)
{
    rr_scheduler rr = { 0 };
    size_t n = 0;

    work[0] = 5;
    work[1] = 1;
    work[2] = 3;
    memset(order, 0, sizeof order);
    rr_run(&rr, 3, 2, step, &n);
    CHECK(strcmp(order, "AABCC") == 0);
    rr_run(&rr, 3, 2, step, &n);              /* starts at B this time */
    CHECK(strcmp(order, "AABCCCAA") == 0);
    rr_run(&rr, 0, 2, step, &n);              /* no slots: no work, no crash */
    CHECK(n == 8);
}

int main(void)
{
    RUN(protocol_nick_rules, "Nickname validation at length and character limits",
        "Names are user identity and are echoed to others", "Only 1-16 safe characters accepted");
    RUN(protocol_text_and_numbers, "Control characters and numeric arguments",
        "Stops terminal-escape injection and bad ports", "Bad input rejected");
    RUN(framing_split_and_joined, "Lines split over reads and several lines in one read",
        "TCP is a byte stream", "Exact lines recovered");
    RUN(framing_length_boundaries, "Lines of max and max+1 bytes, CR before LF",
        "Off-by-one protection", "Max accepted, max+1 rejected");
    RUN(framing_overlong_without_newline, "Endless line with no newline",
        "Memory must stay bounded", "Reported once, then recovers");
    RUN(ring_wraps_and_rejects_overflow, "Circular buffer wrap-around and overflow",
        "Core of the slow-client limit", "Order kept; overflow stores nothing");
    RUN(history_keeps_newest, "History ring overwrite", "Replay must be bounded",
        "Only the newest 20 kept, oldest first");
    RUN(hash_add_find_case, "Hash table add, find, remove", "Nicknames must be unique",
        "Case-insensitive lookup; duplicates refused");
    RUN(hash_delete_keeps_chains, "Backward-shift deletion with many collisions",
        "A broken probe chain would lose users", "Every remaining name still found");
    RUN(round_robin_budget_and_rotation, "Round-robin budget and rotating start",
        "No client may starve others", "At most 2 steps each; start rotates");
    return total_failed ? 1 : 0;
}
