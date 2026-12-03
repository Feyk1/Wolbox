#include "wolbox/scan_plan.h"

#include <stdbool.h>

size_t wolbox_scan_ipv4_hosts(uint32_t ip, uint32_t mask, uint32_t *out,
                              size_t max)
{
    uint32_t network = ip & 0xFFFFFF00U;
    uint32_t first = network + 1U;
    uint32_t last = network + 254U;
    uint32_t subnet = ip & mask;
    uint32_t broadcast = subnet | ~mask;
    size_t count = 0U;
    uint32_t candidate;

    if ((out == NULL) || (max == 0U) || (mask == 0U)) {
        return 0U;
    }
    for (candidate = first; candidate <= last; candidate++) {
        if ((candidate == ip) || (candidate == subnet) ||
            (candidate == broadcast) || ((candidate & mask) != subnet)) {
            continue;
        }
        out[count++] = candidate;
        if (count == max) {
            break;
        }
    }
    return count;
}
