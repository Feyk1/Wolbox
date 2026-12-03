#ifndef WOLBOX_SCAN_H
#define WOLBOX_SCAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "wolbox/scan_plan.h"

typedef struct {
    uint8_t ip[4];
    uint8_t mac[6];
} wolbox_scan_host_t;

/**
 * @brief ARP sweep of the local /24.
 *
 * Probes every usable address, collects replies from the ARP table and returns
 * them in ascending IP order. The sweep is capped at a /24 even on wider
 * netmasks. Must be called with the STA interface up.
 *
 * @param timeout_ms Soft budget; per-batch delay is derived from it (500–10000).
 * @param hosts      Output array of at least `max` entries.
 * @param max        Capacity of `hosts` (normally WOLBOX_SCAN_MAX_HOSTS).
 * @param count      Number of hosts found.
 * @param duration_ms Actual elapsed time, if not NULL.
 * @return false when the interface is down or the ARP scheduler fails.
 */
bool wolbox_scan_lan(uint32_t timeout_ms, wolbox_scan_host_t *hosts, size_t max,
                     size_t *count, uint32_t *duration_ms);

#endif /* WOLBOX_SCAN_H */
