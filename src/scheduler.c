#include "scheduler.h"

void rr_run(rr_scheduler *rr, size_t slots, size_t budget, rr_step step, void *context)
{
    if (slots == 0) {
        return;
    }
    for (size_t k = 0; k < slots; k++) {
        size_t slot = (rr->cursor + k) % slots;

        for (size_t used = 0; used < budget; used++) {
            if (!step(context, slot)) {
                break;
            }
        }
    }
    rr->cursor = (rr->cursor + 1) % slots;
}
