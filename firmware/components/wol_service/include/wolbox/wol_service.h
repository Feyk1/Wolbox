#ifndef WOLBOX_WOL_SERVICE_H
#define WOLBOX_WOL_SERVICE_H

#include <stdbool.h>
#include <stdint.h>

#include "wolbox/device.h"
#include "wolbox/mac.h"

typedef struct {
    bool limited;
    bool directed;
    bool unicast;
} wolbox_wol_result_t;

/**
 * @brief Sends the magic packet to one MAC.
 *
 * `mode` is a WOLBOX_DEVICE_MODE_* value. AUTO tries limited broadcast,
 * directed broadcast and unicast (when `last_ip` is non-zero); BROADCAST sends
 * the two broadcasts; UNICAST requires `last_ip`.
 *
 * @param last_ip Four bytes or NULL/zero when unknown.
 * @return true if at least one frame was sent.
 */
bool wolbox_wol_send(const uint8_t mac[WOLBOX_MAC_SIZE], uint8_t mode,
                     const uint8_t last_ip[4],
                     wolbox_wol_result_t *result);

#endif /* WOLBOX_WOL_SERVICE_H */
