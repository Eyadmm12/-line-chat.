/* Round-robin scheduler with a fixed work budget per client per pass. */
#ifndef LC_SCHEDULER_H
#define LC_SCHEDULER_H

#include <stddef.h>

/* Does one unit of work for slot; returns non-zero if it did something. */
typedef int (*rr_step)(void *context, size_t slot);

typedef struct {
    size_t cursor;   /* slot served first on the next pass */
} rr_scheduler;

/* One pass over `slots`, at most `budget` steps each. */
void rr_run(rr_scheduler *rr, size_t slots, size_t budget, rr_step step, void *context);

#endif
