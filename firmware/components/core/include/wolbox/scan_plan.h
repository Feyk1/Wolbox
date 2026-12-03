#ifndef WOLBOX_SCAN_PLAN_H
#define WOLBOX_SCAN_PLAN_H

#include <stddef.h>
#include <stdint.h>

#define WOLBOX_SCAN_MAX_HOSTS 254U

/*
 * Builds the list of hosts to probe in the local /24.
 *
 * Addresses are host-order uint32_t (192.168.1.42 == 0xC0A8012A). The sweep is
 * capped at a /24 around `ip`; narrower masks (for example /25 or /26) only
 * exclude addresses outside their subnet. Network, broadcast and own address
 * are skipped.
 *
 * @return Number of addresses written, at most WOLBOX_SCAN_MAX_HOSTS.
 */
size_t wolbox_scan_ipv4_hosts(uint32_t ip, uint32_t mask, uint32_t *out,
                              size_t max);

#endif /* WOLBOX_SCAN_PLAN_H */
