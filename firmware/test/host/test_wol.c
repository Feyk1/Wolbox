#include <string.h>

#include "test_util.h"

#include "wolbox/wol.h"

int main(void)
{
    uint8_t mac[WOLBOX_MAC_SIZE];
    uint8_t packet[WOLBOX_WOL_PACKET_SIZE];
    size_t i;

    CHECK(wolbox_mac_parse("AA:BB:CC:DD:EE:FF", mac));
    CHECK(wolbox_wol_build_packet(mac, packet));

    for (i = 0U; i < WOLBOX_MAC_SIZE; i++) {
        CHECK_EQ_U32(0xFFU, packet[i]);
    }
    for (i = 0U; i < 16U; i++) {
        CHECK(memcmp(packet + WOLBOX_MAC_SIZE + (i * WOLBOX_MAC_SIZE), mac,
                     WOLBOX_MAC_SIZE) == 0);
    }

    CHECK(!wolbox_wol_build_packet(NULL, packet));
    CHECK(!wolbox_wol_build_packet(mac, NULL));

    return 0;
}
