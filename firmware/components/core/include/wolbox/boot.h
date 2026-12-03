#ifndef WOLBOX_BOOT_H
#define WOLBOX_BOOT_H

#include <stdbool.h>
#include <stdint.h>

#define WOLBOX_BOOT_FORCE_COUNT 3U

/*
 * Dirty-boot state machine.
 *
 * The current boot counts as dirty: if the previous boot did not reach the
 * clean mark, the counter increments; otherwise it starts at 1. Three
 * consecutive dirty boots force the provisioning AP. The caller persists
 * `count` and `dirty`, and calls mark_clean after 30 s of operation.
 */
typedef struct {
    uint8_t count;
    bool dirty;
    bool force_ap;
} wolbox_boot_state_t;

/** @brief Applies one boot; previous_dirty comes from NVS. */
void wolbox_boot_state_on_boot(wolbox_boot_state_t *state,
                               bool previous_dirty);

/** @brief Clears the counter after a stable boot. */
void wolbox_boot_state_mark_clean(wolbox_boot_state_t *state);

#endif /* WOLBOX_BOOT_H */
