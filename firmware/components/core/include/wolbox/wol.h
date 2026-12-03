#ifndef WOLBOX_WOL_H
#define WOLBOX_WOL_H

#include <stdbool.h>
#include <stdint.h>

#include "wolbox/mac.h"

#define WOLBOX_WOL_PACKET_SIZE 102U

/**
 * @brief Builds the 102-byte magic packet: 6 x FF + 16 x MAC.
 *
 * @param mac Six-byte destination MAC.
 * @param out Buffer of WOLBOX_WOL_PACKET_SIZE bytes.
 * @return true on success; false if the MAC is invalid or pointers are NULL.
 */
bool wolbox_wol_build_packet(const uint8_t mac[WOLBOX_MAC_SIZE],
                             uint8_t out[WOLBOX_WOL_PACKET_SIZE]);

#endif /* WOLBOX_WOL_H */
