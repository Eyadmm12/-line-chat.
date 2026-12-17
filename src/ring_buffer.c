#include "ring_buffer.h"

#include <stdlib.h>
#include <string.h>

int ring_init(ring_buffer *r, size_t capacity)
{
    r->data = capacity > 0 ? malloc(capacity) : NULL;
    r->capacity = r->data != NULL ? capacity : 0;
    r->head = 0;
    r->len = 0;
    return r->data != NULL ? 0 : -1;
}

void ring_free(ring_buffer *r)
{
    free(r->data);
    r->data = NULL;
    r->capacity = r->head = r->len = 0;
}

int ring_push(ring_buffer *r, const char *src, size_t n)
{
    size_t tail;
    size_t first;

    if (n > r->capacity - r->len) {
        return -1;
    }
    if (n == 0) {
        return 0;
    }
    tail = (r->head + r->len) % r->capacity;
    first = r->capacity - tail;
    if (first > n) {
        first = n;
    }
    memcpy(r->data + tail, src, first);
    memcpy(r->data, src + first, n - first);
    r->len += n;
    return 0;
}

const char *ring_peek(const ring_buffer *r, size_t *n)
{
    size_t run = r->capacity - r->head;

    *n = r->len < run ? r->len : run;
    return r->data + r->head;
}

void ring_consume(ring_buffer *r, size_t n)
{
    if (n > r->len) {
        n = r->len;
    }
    r->len -= n;
    r->head = r->len == 0 ? 0 : (r->head + n) % r->capacity;
}
