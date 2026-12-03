#include <string.h>

#include "test_util.h"

#include "wolbox/mac.h"

int main(void)
{
    uint8_t mac[WOLBOX_MAC_SIZE];
    char text[WOLBOX_MAC_TEXT_SIZE];

    CHECK(wolbox_mac_parse("AA:BB:CC:DD:EE:FF", mac));
    CHECK_EQ_U32(0xAAU, mac[0]);
    CHECK_EQ_U32(0xFFU, mac[5]);

    CHECK(wolbox_mac_format(mac, text));
    CHECK(strcmp(text, "AA:BB:CC:DD:EE:FF") == 0);

    CHECK(wolbox_mac_parse("aa-bb-cc-dd-ee-ff", mac));
    CHECK(wolbox_mac_format(mac, text));
    CHECK(strcmp(text, "AA:BB:CC:DD:EE:FF") == 0);

    CHECK(wolbox_mac_parse("aabbccddeeff", mac));
    CHECK(wolbox_mac_format(mac, text));
    CHECK(strcmp(text, "AA:BB:CC:DD:EE:FF") == 0);

    CHECK(!wolbox_mac_parse("00:00:00:00:00:00", mac));
    CHECK(!wolbox_mac_parse("FF:FF:FF:FF:FF:FF", mac));
    CHECK(!wolbox_mac_parse("AA:BB:CC:DD:EE", mac));
    CHECK(!wolbox_mac_parse("AA:BB:CC:DD:EE:GG", mac));
    CHECK(!wolbox_mac_parse("AA:BB:CC:DD:EE:FF:00", mac));
    CHECK(!wolbox_mac_parse(NULL, mac));

    return 0;
}
