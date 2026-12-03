#include "wolbox/boot.h"

#include <stddef.h>

void wolbox_boot_state_on_boot(wolbox_boot_state_t *state,
                               bool previous_dirty)
{
    if (state == NULL) {
        return;
    }
    if (previous_dirty) {
        if (state->count < 255U) {
            state->count++;
        }
    } else {
        state->count = 1U;
    }
    state->dirty = true;
    state->force_ap = state->count >= WOLBOX_BOOT_FORCE_COUNT;
    if (state->force_ap) {
        state->count = 0U;
    }
}

void wolbox_boot_state_mark_clean(wolbox_boot_state_t *state)
{
    if (state == NULL) {
        return;
    }
    state->count = 0U;
    state->dirty = false;
    state->force_ap = false;
}
