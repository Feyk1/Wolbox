#include "wolbox/device.h"

#include <string.h>

#include "wolbox/crc32.h"
#include "wolbox/mac.h"

#define DEVICE_LIST_MAGIC 0x57444556U /* "WDEV" */
#define DEVICE_LIST_VERSION 1U
#define DEVICE_LIST_HEADER 8U
#define DEVICE_LIST_CRC_OFFSET \
    (WOLBOX_DEVICE_LIST_SIZE - 4U)
#define DEVICE_LIST_BODY_SIZE \
    (WOLBOX_DEVICE_LIST_SIZE - 4U)

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8U));
}

static uint32_t get_u32(const uint8_t *p)
{
    return ((uint32_t)p[0]) | ((uint32_t)p[1] << 8U) |
           ((uint32_t)p[2] << 16U) | ((uint32_t)p[3] << 24U);
}

static void put_u16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)(value & 0xFFU);
    p[1] = (uint8_t)((value >> 8U) & 0xFFU);
}

static void put_u32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value & 0xFFU);
    p[1] = (uint8_t)((value >> 8U) & 0xFFU);
    p[2] = (uint8_t)((value >> 16U) & 0xFFU);
    p[3] = (uint8_t)((value >> 24U) & 0xFFU);
}

void wolbox_device_list_init(wolbox_device_list_t *list)
{
    if (list != NULL) {
        (void)memset(list, 0, sizeof(*list));
    }
}

int wolbox_device_list_find(const wolbox_device_list_t *list,
                            const char *name)
{
    uint16_t i;

    if ((list == NULL) || (name == NULL)) {
        return -1;
    }
    for (i = 0U; i < list->count; i++) {
        if (strcmp(list->items[i].name, name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

/* MACs are unique too: the same target may not be stored twice. */
int wolbox_device_list_find_mac(const wolbox_device_list_t *list,
                                const uint8_t mac[WOLBOX_DEVICE_MAC_SIZE])
{
    uint16_t i;

    if ((list == NULL) || (mac == NULL)) {
        return -1;
    }
    for (i = 0U; i < list->count; i++) {
        if (memcmp(list->items[i].mac, mac, WOLBOX_DEVICE_MAC_SIZE) == 0) {
            return (int)i;
        }
    }
    return -1;
}

bool wolbox_device_list_add(wolbox_device_list_t *list,
                            const wolbox_device_t *device)
{
    size_t name_len;

    if ((list == NULL) || (device == NULL) ||
        (list->count >= WOLBOX_DEVICE_MAX) ||
        (!wolbox_mac_is_valid(device->mac))) {
        return false;
    }
    name_len = strlen(device->name);
    if ((name_len == 0U) || (name_len >= WOLBOX_DEVICE_NAME_SIZE) ||
        (wolbox_device_list_find(list, device->name) >= 0) ||
        (wolbox_device_list_find_mac(list, device->mac) >= 0) ||
        (device->mode > (uint8_t)WOLBOX_DEVICE_MODE_UNICAST)) {
        return false;
    }
    list->items[list->count] = *device;
    list->count++;
    return true;
}

bool wolbox_device_list_update(wolbox_device_list_t *list, const char *name,
                               const uint8_t mac[WOLBOX_DEVICE_MAC_SIZE],
                               uint8_t mode)
{
    int index;
    int other;

    if ((list == NULL) || (name == NULL) || (!wolbox_mac_is_valid(mac)) ||
        (mode > (uint8_t)WOLBOX_DEVICE_MODE_UNICAST)) {
        return false;
    }
    index = wolbox_device_list_find(list, name);
    if (index < 0) {
        return false;
    }
    other = wolbox_device_list_find_mac(list, mac);
    if ((other >= 0) && (other != index)) {
        return false;
    }
    (void)memcpy(list->items[index].mac, mac, WOLBOX_DEVICE_MAC_SIZE);
    list->items[index].mode = mode;
    return true;
}

bool wolbox_device_list_remove(wolbox_device_list_t *list, const char *name)
{
    int index;
    uint16_t i;

    if ((list == NULL) || (name == NULL)) {
        return false;
    }
    index = wolbox_device_list_find(list, name);
    if (index < 0) {
        return false;
    }
    for (i = (uint16_t)index; (i + 1U) < list->count; i++) {
        list->items[i] = list->items[i + 1U];
    }
    list->count--;
    (void)memset(&list->items[list->count], 0, sizeof(list->items[0]));
    return true;
}

bool wolbox_device_list_set_last_ip(wolbox_device_list_t *list,
                                    const uint8_t mac[WOLBOX_DEVICE_MAC_SIZE],
                                    const uint8_t ip[4])
{
    int index;

    if ((list == NULL) || (mac == NULL) || (ip == NULL)) {
        return false;
    }
    index = wolbox_device_list_find_mac(list, mac);
    if (index < 0) {
        return false;
    }
    (void)memcpy(list->items[index].last_ip, ip, 4U);
    return true;
}

bool wolbox_device_list_encode(const wolbox_device_list_t *list, uint8_t *buf,
                               size_t *len)
{
    size_t offset = DEVICE_LIST_HEADER;
    uint16_t i;
    uint32_t crc;

    if ((list == NULL) || (buf == NULL) || (len == NULL) ||
        (*len < WOLBOX_DEVICE_LIST_SIZE) ||
        (list->count > WOLBOX_DEVICE_MAX)) {
        return false;
    }
    (void)memset(buf, 0, WOLBOX_DEVICE_LIST_SIZE);
    put_u32(buf, DEVICE_LIST_MAGIC);
    put_u16(buf + 4U, DEVICE_LIST_VERSION);
    put_u16(buf + 6U, list->count);
    for (i = 0U; i < list->count; i++) {
        (void)memcpy(buf + offset, list->items[i].name,
                     WOLBOX_DEVICE_NAME_SIZE);
        offset += WOLBOX_DEVICE_NAME_SIZE;
        (void)memcpy(buf + offset, list->items[i].mac, WOLBOX_DEVICE_MAC_SIZE);
        offset += WOLBOX_DEVICE_MAC_SIZE;
        buf[offset++] = list->items[i].mode;
        buf[offset++] = list->items[i].flags;
        (void)memcpy(buf + offset, list->items[i].last_ip, 4U);
        offset += 4U;
    }
    crc = wolbox_crc32_ieee(buf, DEVICE_LIST_BODY_SIZE);
    put_u32(buf + DEVICE_LIST_CRC_OFFSET, crc);
    *len = WOLBOX_DEVICE_LIST_SIZE;
    return true;
}

bool wolbox_device_list_decode(const uint8_t *buf, size_t len,
                               wolbox_device_list_t *list)
{
    size_t offset = DEVICE_LIST_HEADER;
    uint16_t count;
    uint16_t i;
    uint32_t crc;

    if ((buf == NULL) || (list == NULL) ||
        (len != WOLBOX_DEVICE_LIST_SIZE)) {
        return false;
    }
    if ((get_u32(buf) != DEVICE_LIST_MAGIC) ||
        (get_u16(buf + 4U) != DEVICE_LIST_VERSION)) {
        return false;
    }
    count = get_u16(buf + 6U);
    if (count > WOLBOX_DEVICE_MAX) {
        return false;
    }
    crc = wolbox_crc32_ieee(buf, DEVICE_LIST_BODY_SIZE);
    if (crc != get_u32(buf + DEVICE_LIST_CRC_OFFSET)) {
        return false;
    }

    wolbox_device_list_init(list);
    for (i = 0U; i < count; i++) {
        wolbox_device_t *device = &list->items[i];
        (void)memcpy(device->name, buf + offset, WOLBOX_DEVICE_NAME_SIZE);
        device->name[WOLBOX_DEVICE_NAME_SIZE - 1U] = '\0';
        offset += WOLBOX_DEVICE_NAME_SIZE;
        (void)memcpy(device->mac, buf + offset, WOLBOX_DEVICE_MAC_SIZE);
        offset += WOLBOX_DEVICE_MAC_SIZE;
        device->mode = buf[offset++];
        device->flags = buf[offset++];
        (void)memcpy(device->last_ip, buf + offset, 4U);
        offset += 4U;
        if ((device->name[0] == '\0') ||
            (!wolbox_mac_is_valid(device->mac)) ||
            (device->mode > (uint8_t)WOLBOX_DEVICE_MODE_UNICAST)) {
            return false;
        }
    }
    list->count = count;
    return true;
}
