#include <stdbool.h>

#include "test_util.h"

#include "wolbox/scan_plan.h"

int main(void)
{
    uint32_t hosts[WOLBOX_SCAN_MAX_HOSTS];
    size_t count;
    size_t i;
    bool seen_self = false;

    /* 192.168.1.42/24 -> 253 usable hosts, ascending, without .0/.42/.255. */
    count = wolbox_scan_ipv4_hosts(0xC0A8012AU, 0xFFFFFF00U, hosts,
                                   WOLBOX_SCAN_MAX_HOSTS);
    CHECK(count == 253U);
    CHECK(hosts[0] == 0xC0A80101U);
    CHECK(hosts[count - 1U] == 0xC0A801FEU);
    for (i = 0U; i < count; i++) {
        if (hosts[i] == 0xC0A8012AU) {
            seen_self = true;
        }
    }
    CHECK(!seen_self);

    /* /25 keeps only the lower half and still excludes network/broadcast. */
    count = wolbox_scan_ipv4_hosts(0xC0A8012AU, 0xFFFFFF80U, hosts,
                                   WOLBOX_SCAN_MAX_HOSTS);
    CHECK(count == 125U);
    CHECK(hosts[0] == 0xC0A80101U);
    CHECK(hosts[count - 1U] == 0xC0A8017EU);

    /* A wider mask still scans only the local /24. */
    count = wolbox_scan_ipv4_hosts(0xC0A8012AU, 0xFFFF0000U, hosts,
                                   WOLBOX_SCAN_MAX_HOSTS);
    CHECK(count == 253U);

    /* Small buffers are honored. */
    count = wolbox_scan_ipv4_hosts(0xC0A8012AU, 0xFFFFFF00U, hosts, 4U);
    CHECK(count == 4U);
    CHECK(hosts[3] == 0xC0A80104U);

    count = wolbox_scan_ipv4_hosts(0xC0A8012AU, 0xFFFFFF00U, NULL, 4U);
    CHECK(count == 0U);

    count = wolbox_scan_ipv4_hosts(0xC0A8012AU, 0U, hosts, 4U);
    CHECK(count == 0U);

    return 0;
}
