#ifndef WOLBOX_OUI_H
#define WOLBOX_OUI_H

#include <stdint.h>

/**
 * @brief Best-effort vendor name for a MAC's OUI, or NULL when unknown.
 *
 * The table is deliberately small: it covers common home and office vendors
 * instead of shipping the multi-megabyte IEEE registry. NULL is a normal result.
 */
const char *wolbox_oui_vendor(const uint8_t mac[6]);

#endif /* WOLBOX_OUI_H */
