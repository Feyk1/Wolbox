#include "wolbox/wol.h"

#include <string.h>

bool wolbox_wol_build_packet(const uint8_t mac[WOLBOX_MAC_SIZE],
                             uint8_t out[WOLBOX_WOL_PACKET_SIZE])
{
    size_t i;

    if ((mac == NULL) || (out == NULL) || (!wolbox_mac_is_valid(mac))) {
        return false;
    }

    (void)memset(out, 0xFF, WOLBOX_MAC_SIZE);
    for (i = 0U; i < 16U; i++) {
        (void)memcpy(out + WOLBOX_MAC_SIZE + (i * WOLBOX_MAC_SIZE), mac,
                     WOLBOX_MAC_SIZE);
    }
    return true;
}
