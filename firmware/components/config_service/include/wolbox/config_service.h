#ifndef WOLBOX_CONFIG_SERVICE_H
#define WOLBOX_CONFIG_SERVICE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "wolbox/config.h"
#include "wolbox/crypto.h"
#include "wolbox/device.h"
#include "wolbox/kv.h"

typedef struct {
    const wolbox_kv_t *kv;
    const wolbox_crypto_t *crypto;
    wolbox_settings_t settings;
    uint32_t seq;
    uint8_t active_slot;
    uint8_t device_key[32];
    bool ready;
} wolbox_config_service_t;

/**
 * @brief Loads config + device key, creating defaults on first boot.
 */
bool wolbox_config_service_init(wolbox_config_service_t *service,
                                const wolbox_kv_t *kv,
                                const wolbox_crypto_t *crypto,
                                const uint8_t mac[6]);

/** @brief Writes the current settings to the inactive slot and commits. */
bool wolbox_config_service_save(wolbox_config_service_t *service);

/** @brief Sets a new API key (salt generated here) and saves the config. */
bool wolbox_config_service_set_api_key(wolbox_config_service_t *service,
                                       const uint8_t key[32]);

/** @brief Verifies a raw API key against the stored salt+hash. */
bool wolbox_config_service_verify_api_key(
    const wolbox_config_service_t *service, const uint8_t key[32]);

/** @brief Clears the API key (zero salt+hash) and saves the config. */
bool wolbox_config_service_clear_api_key(wolbox_config_service_t *service);

/** @brief Seals a secret under `key` and stores it in NVS. */
bool wolbox_config_service_seal(wolbox_config_service_t *service,
                                const char *key, const uint8_t *plain,
                                size_t len);

/** @brief Opens a secret stored under `key`. */
bool wolbox_config_service_open(wolbox_config_service_t *service,
                                const char *key, uint8_t *plain, size_t *len);

/** @brief Reads/updates the dirty-boot counter; sets `force_ap`. */
bool wolbox_config_service_boot_begin(wolbox_config_service_t *service,
                                      bool *force_ap);

/** @brief Clears the dirty-boot counter after a stable boot. */
bool wolbox_config_service_boot_mark_clean(wolbox_config_service_t *service);

/** @brief Saves the LED type/pin, rolling back on write failure. */
bool wolbox_config_service_set_led(wolbox_config_service_t *service,
                                   uint8_t type, uint8_t pin);

/** @brief Enables/disables one channel bit, rolling back on failure. */
bool wolbox_config_service_set_channel(wolbox_config_service_t *service,
                                       uint8_t channel, bool enabled);

/** @brief Clears the counter and restarts the device cleanly. */
bool wolbox_config_service_clean_reboot(wolbox_config_service_t *service);

/** @brief Loads the saved device list (empty on first boot/corruption). */
bool wolbox_config_service_devices_load(wolbox_config_service_t *service,
                                        wolbox_device_list_t *list);

/** @brief Saves the device list to NVS. */
bool wolbox_config_service_devices_save(wolbox_config_service_t *service,
                                        const wolbox_device_list_t *list);

#endif /* WOLBOX_CONFIG_SERVICE_H */
