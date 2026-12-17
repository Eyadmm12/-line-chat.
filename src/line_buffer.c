#include "line_buffer.h"

#include <string.h>

void lb_init(line_buffer *lb, size_t max_line)
{
    lb->len = 0;
    lb->max_line = max_line;
    lb->discarding = 0;
}

char *lb_reserve(line_buffer *lb, size_t *space)
{
    *space = LB_CAPACITY - lb->len;
    return lb->data + lb->len;
}

void lb_commit(line_buffer *lb, size_t n)
{
    size_t space = LB_CAPACITY - lb->len;

    lb->len += n < space ? n : space;
}

static void drop(line_buffer *lb, size_t n)
{
    memmove(lb->data, lb->data + n, lb->len - n);
    lb->len -= n;
}

lb_result lb_next(line_buffer *lb, char *out, size_t *out_len)
{
    for (;;) {
        char *newline = memchr(lb->data, '\n', lb->len);

        if (lb->discarding) {
            if (newline == NULL) {
                lb->len = 0;
                return LB_NONE;
            }
            drop(lb, (size_t)(newline - lb->data) + 1);
            lb->discarding = 0;
            continue;
        }
        if (newline != NULL) {
            size_t used = (size_t)(newline - lb->data) + 1;
            size_t len = used - 1;

            if (len > 0 && lb->data[len - 1] == '\r') {
                len--;
            }
            if (len > lb->max_line) {
                drop(lb, used);
                return LB_TOO_LONG;
            }
            memcpy(out, lb->data, len);
            out[len] = '\0';
            *out_len = len;
            drop(lb, used);
            return LB_LINE;
        }
        /* One extra byte is allowed for a CR whose LF has not arrived yet. */
        if (lb->len > lb->max_line + 1) {
            lb->len = 0;
            lb->discarding = 1;
            return LB_TOO_LONG;
        }
        return LB_NONE;
    }
}

int lb_pending(const line_buffer *lb)
{
    return memchr(lb->data, '\n', lb->len) != NULL ||
           (!lb->discarding && lb->len > lb->max_line + 1);
}
