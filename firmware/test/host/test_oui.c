#include <string.h>

#include "test_util.h"

#include "wolbox/oui.h"

int main(void)
{
    const uint8_t espressif[6] = {0x24, 0x0A, 0xC4, 0x11, 0x22, 0x33};
    const uint8_t intel[6] = {0x00, 0x1B, 0x21, 0xAA, 0xBB, 0xCC};
    const uint8_t raspberry[6] = {0xB8, 0x27, 0xEB, 0x01, 0x02, 0x03};
    const uint8_t unknown[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};

    CHECK(strcmp(wolbox_oui_vendor(espressif), "Espressif") == 0);
    CHECK(strcmp(wolbox_oui_vendor(intel), "Intel") == 0);
    CHECK(strcmp(wolbox_oui_vendor(raspberry), "Raspberry Pi") == 0);
    CHECK(wolbox_oui_vendor(unknown) == NULL);
    CHECK(wolbox_oui_vendor(NULL) == NULL);

    return 0;
}
