#ifndef WOLBOX_CONFIG_H
#define WOLBOX_CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "wolbox/auth.h"

#define WOLBOX_CONFIG_MAGIC 0x574F4C42U /* "WOLB" */
#define WOLBOX_CONFIG_SCHEMA 1U
#define WOLBOX_CONFIG_RECORD_SIZE 128U
#define WOLBOX_CONFIG_CRC_OFFSET 124U
#define WOLBOX_CONFIG_SSID_SIZE 33U

#define WOLBOX_CHANNEL_TELEGRAM 0x01U
#define WOLBOX_CHANNEL_WORKER 0x02U
#define WOLBOX_CHANNEL_TAILSCALE 0x04U

typedef enum {
    WOLBOX_LED_NONE = 0,
    WOLBOX_LED_PLAIN = 1,
    WOLBOX_LED_WS2812 = 2
} wolbox_led_type_t;

typedef struct {
    char device_id[WOLBOX_DEVICE_ID_SIZE];
    uint8_t api_salt[WOLBOX_API_SALT_SIZE];
    uint8_t api_hash[WOLBOX_SHA256_SIZE];
    char wifi_ssid[WOLBOX_CONFIG_SSID_SIZE];
    uint8_t wifi_configured;
    uint8_t channels_enabled;
    uint8_t led_type;
    uint8_t led_pin;
    uint8_t lang;
} wolbox_settings_t;

typedef struct {
    uint8_t bytes[WOLBOX_CONFIG_RECORD_SIZE];
} wolbox_config_record_t;

typedef enum {
    WOLBOX_CONFIG_SLOT_NONE = 0,
    WOLBOX_CONFIG_SLOT_A = 1,
    WOLBOX_CONFIG_SLOT_B = 2
} wolbox_config_slot_t;

/** @brief Defaults: device id, LED plain GPIO2, no channels, no API key. */
void wolbox_config_defaults(wolbox_settings_t *settings,
                            const char *device_id);

/** @brief Encodes settings+seq into the fixed 128-byte record. */
bool wolbox_config_record_encode(const wolbox_settings_t *settings,
                                 uint32_t seq,
                                 wolbox_config_record_t *record);

/** @brief Decodes a record; returns false if it is invalid. */
bool wolbox_config_record_decode(const wolbox_config_record_t *record,
                                 wolbox_settings_t *settings);

/** @brief Validates magic, schema, strings and CRC32. */
bool wolbox_config_record_validate(const wolbox_config_record_t *record);

/** @brief Returns the record sequence number (0 if invalid). */
uint32_t wolbox_config_record_seq(const wolbox_config_record_t *record);

/**
 * @brief Chooses the newest valid slot.
 *
 * @return true if one slot is valid; false if both are invalid.
 */
bool wolbox_config_choose(const wolbox_config_record_t *a,
                          const wolbox_config_record_t *b,
                          wolbox_config_slot_t *slot,
                          wolbox_settings_t *settings);

#endif /* WOLBOX_CONFIG_H */
