/* Circular buffer holding the most recent chat lines. */
#ifndef LC_HISTORY_H
#define LC_HISTORY_H

#include <stddef.h>
#include "protocol.h"

#define LC_HISTORY_SIZE 20

typedef struct {
    char lines[LC_HISTORY_SIZE][LC_MAX_SERVER_LINE + 1];
    size_t next;
    size_t count;
} history;

void history_init(history *h);
void history_add(history *h, const char *line);  /* overwrites the oldest when full */
const char *history_get(const history *h, size_t i); /* 0 = oldest; NULL if out of range */

#endif
