/* Turns a TCP byte stream into complete lines. */
#ifndef LC_LINE_BUFFER_H
#define LC_LINE_BUFFER_H

#include <stddef.h>

#define LB_CAPACITY 2048

typedef enum { LB_NONE, LB_LINE, LB_TOO_LONG } lb_result;

typedef struct {
    char data[LB_CAPACITY];
    size_t len;
    size_t max_line;
    int discarding;      /* skipping the rest of an over-long line */
} line_buffer;

/* max_line must be smaller than LB_CAPACITY - 2. */
void lb_init(line_buffer *lb, size_t max_line);
/* Returns where to write and how many bytes fit; follow with lb_commit. */
char *lb_reserve(line_buffer *lb, size_t *space);
void lb_commit(line_buffer *lb, size_t n);
/* out needs max_line + 1 bytes. out_len may exceed strlen(out) if NULs were sent. */
lb_result lb_next(line_buffer *lb, char *out, size_t *out_len);
/* Non-zero if lb_next still has work to do without receiving more data. */
int lb_pending(const line_buffer *lb);

#endif
