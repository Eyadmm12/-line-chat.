#include "history.h"

#include <stdio.h>

void history_init(history *h)
{
    h->next = 0;
    h->count = 0;
}

void history_add(history *h, const char *line)
{
    snprintf(h->lines[h->next], sizeof h->lines[h->next], "%s", line);
    h->next = (h->next + 1) % LC_HISTORY_SIZE;
    if (h->count < LC_HISTORY_SIZE) {
        h->count++;
    }
}

const char *history_get(const history *h, size_t i)
{
    if (i >= h->count) {
        return NULL;
    }
    return h->lines[(h->next + LC_HISTORY_SIZE - h->count + i) % LC_HISTORY_SIZE];
}
