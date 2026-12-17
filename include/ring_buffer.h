/* Bounded circular byte queue: one per client for outgoing data. */
#ifndef LC_RING_BUFFER_H
#define LC_RING_BUFFER_H

#include <stddef.h>

typedef struct {
    char *data;
    size_t capacity;
    size_t head;   /* oldest byte */
    size_t len;
} ring_buffer;

int  ring_init(ring_buffer *r, size_t capacity);   /* 0 on success */
void ring_free(ring_buffer *r);
/* All or nothing: returns -1 and stores nothing if n bytes do not fit. */
int  ring_push(ring_buffer *r, const char *src, size_t n);
/* Longest contiguous run of queued bytes. */
const char *ring_peek(const ring_buffer *r, size_t *n);
void ring_consume(ring_buffer *r, size_t n);

#endif
