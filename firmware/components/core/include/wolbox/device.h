#ifndef WOLBOX_DEVICE_H
#define WOLBOX_DEVICE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define WOLBOX_DEVICE_MAX 10U
#define WOLBOX_DEVICE_NAME_SIZE 32U
#define WOLBOX_DEVICE_MAC_SIZE 6U
#define WOLBOX_DEVICE_RECORD_SIZE 44U
#define WOLBOX_DEVICE_LIST_SIZE                                          \
    (8U + (WOLBOX_DEVICE_MAX * WOLBOX_DEVICE_RECORD_SIZE) + 4U)

typedef enum {
    WOLBOX_DEVICE_MODE_AUTO = 0,
    WOLBOX_DEVICE_MODE_BROADCAST = 1,
    WOLBOX_DEVICE_MODE_UNICAST = 2
} wolbox_device_mode_t;

typedef struct {
    char name[WOLBOX_DEVICE_NAME_SIZE];
    uint8_t mac[WOLBOX_DEVICE_MAC_SIZE];
    uint8_t mode;
    uint8_t flags;
    uint8_t last_ip[4];
} wolbox_device_t;

typedef struct {
    uint16_t count;
    wolbox_device_t items[WOLBOX_DEVICE_MAX];
} wolbox_device_list_t;

void wolbox_device_list_init(wolbox_device_list_t *list);

/** @brief Returns the index or -1. */
int wolbox_device_list_find(const wolbox_device_list_t *list,
                            const char *name);

/** @brief Returns the index of the device with this MAC, or -1. */
int wolbox_device_list_find_mac(const wolbox_device_list_t *list,
                                const uint8_t mac[WOLBOX_DEVICE_MAC_SIZE]);

/** @brief Adds a device; rejects duplicate names/MACs, full list, bad MAC. */
bool wolbox_device_list_add(wolbox_device_list_t *list,
                            const wolbox_device_t *device);

/** @brief Updates MAC/mode by name; names are immutable and MACs unique. */
bool wolbox_device_list_update(wolbox_device_list_t *list, const char *name,
                               const uint8_t mac[WOLBOX_DEVICE_MAC_SIZE],
                               uint8_t mode);

bool wolbox_device_list_remove(wolbox_device_list_t *list, const char *name);

/** @brief Stores `last_ip` for the device with this MAC; false if absent. */
bool wolbox_device_list_set_last_ip(wolbox_device_list_t *list,
                                    const uint8_t mac[WOLBOX_DEVICE_MAC_SIZE],
                                    const uint8_t ip[4]);

/** @brief Encodes the fixed-size NVS blob. */
bool wolbox_device_list_encode(const wolbox_device_list_t *list, uint8_t *buf,
                               size_t *len);

/** @brief Decodes and validates a fixed-size NVS blob. */
bool wolbox_device_list_decode(const uint8_t *buf, size_t len,
                               wolbox_device_list_t *list);

#endif /* WOLBOX_DEVICE_H */
