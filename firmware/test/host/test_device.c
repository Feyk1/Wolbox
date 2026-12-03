#include <stdio.h>
#include <string.h>

#include "test_util.h"

#include "wolbox/device.h"

static wolbox_device_t make_device(const char *name, uint8_t last)
{
    wolbox_device_t device;

    (void)memset(&device, 0, sizeof(device));
    (void)snprintf(device.name, sizeof(device.name), "%s", name);
    device.mac[0] = 0xAAU;
    device.mac[1] = 0xBBU;
    device.mac[2] = 0xCCU;
    device.mac[3] = 0xDDU;
    device.mac[4] = 0xEEU;
    device.mac[5] = last;
    device.mode = WOLBOX_DEVICE_MODE_AUTO;
    return device;
}

int main(void)
{
    wolbox_device_list_t list;
    wolbox_device_list_t decoded;
    wolbox_device_t device;
    uint8_t blob[WOLBOX_DEVICE_LIST_SIZE];
    size_t blob_len = sizeof(blob);
    uint8_t mac[6] = {1U, 2U, 3U, 4U, 5U, 6U};

    wolbox_device_list_init(&list);
    device = make_device("pc", 0x01U);
    CHECK(wolbox_device_list_add(&list, &device));
    CHECK(list.count == 1U);
    CHECK(wolbox_device_list_find(&list, "pc") == 0);
    CHECK(!wolbox_device_list_add(&list, &device));

    device = make_device("tv", 0x02U);
    CHECK(wolbox_device_list_add(&list, &device));
    CHECK(wolbox_device_list_find(&list, "tv") == 1);
    CHECK(wolbox_device_list_update(&list, "tv", mac,
                                    WOLBOX_DEVICE_MODE_BROADCAST));
    CHECK(list.items[1].mac[0] == 1U);
    CHECK(list.items[1].mode == WOLBOX_DEVICE_MODE_BROADCAST);

    /* The same MAC may not be stored twice. */
    device = make_device("dupe-mac", 0x01U);
    CHECK(!wolbox_device_list_add(&list, &device));
    CHECK(!wolbox_device_list_update(&list, "tv", list.items[0].mac,
                                     WOLBOX_DEVICE_MODE_AUTO));
    CHECK(list.items[1].mac[0] == 1U);

    {
        uint8_t last_ip[4] = {192U, 168U, 1U, 50U};
        uint8_t unknown_mac[6] = {9U, 9U, 9U, 9U, 9U, 9U};

        CHECK(wolbox_device_list_set_last_ip(&list, list.items[0].mac,
                                             last_ip));
        CHECK(list.items[0].last_ip[3] == 50U);
        CHECK(!wolbox_device_list_set_last_ip(&list, unknown_mac, last_ip));
    }

    CHECK(wolbox_device_list_encode(&list, blob, &blob_len));
    CHECK(blob_len == WOLBOX_DEVICE_LIST_SIZE);
    CHECK(wolbox_device_list_decode(blob, blob_len, &decoded));
    CHECK(decoded.count == 2U);
    CHECK(strcmp(decoded.items[0].name, "pc") == 0);
    CHECK(strcmp(decoded.items[1].name, "tv") == 0);
    CHECK(decoded.items[1].mac[0] == 1U);
    CHECK(decoded.items[0].last_ip[2] == 1U);
    CHECK(decoded.items[0].last_ip[3] == 50U);

    blob[20] ^= 0xFFU;
    CHECK(!wolbox_device_list_decode(blob, blob_len, &decoded));

    CHECK(wolbox_device_list_remove(&list, "pc"));
    CHECK(list.count == 1U);
    CHECK(wolbox_device_list_find(&list, "pc") < 0);

    wolbox_device_list_init(&list);
    for (uint8_t i = 0U; i < WOLBOX_DEVICE_MAX; i++) {
        char name[8];
        (void)snprintf(name, sizeof(name), "d%u", (unsigned)i);
        device = make_device(name, (uint8_t)(0x10U + i));
        CHECK(wolbox_device_list_add(&list, &device));
    }
    device = make_device("full", 0x20U);
    CHECK(!wolbox_device_list_add(&list, &device));

    return 0;
}
