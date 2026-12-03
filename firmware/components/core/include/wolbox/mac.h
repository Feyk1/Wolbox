#ifndef WOLBOX_MAC_H
#define WOLBOX_MAC_H

#include <stdbool.h>
#include <stdint.h>

#define WOLBOX_MAC_SIZE 6U
#define WOLBOX_MAC_TEXT_SIZE 18U /* "AA:BB:CC:DD:EE:FF" + NUL */

/**
 * @brief Parses a MAC from "AA:BB:CC:DD:EE:FF", "aa-bb-..." or 12 hex digits.
 *
 * @param text NUL-terminated input.
 * @param out  Six-byte output.
 * @return true if the text is a valid unicast or broadcast MAC.
 */
bool wolbox_mac_parse(const char *text, uint8_t out[WOLBOX_MAC_SIZE]);

/**
 * @brief Formats a MAC as uppercase colon-separated text.
 *
 * @param mac Six-byte MAC.
 * @param out Buffer of at least WOLBOX_MAC_TEXT_SIZE bytes.
 * @return true on success.
 */
bool wolbox_mac_format(const uint8_t mac[WOLBOX_MAC_SIZE],
                       char out[WOLBOX_MAC_TEXT_SIZE]);

/**
 * @brief A MAC is valid for WoL when it is neither all zero nor all ones.
 */
bool wolbox_mac_is_valid(const uint8_t mac[WOLBOX_MAC_SIZE]);

#endif /* WOLBOX_MAC_H */
