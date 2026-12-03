#include "wolbox/config.h"

#include <string.h>

#include "wolbox/crc32.h"

#define OFF_MAGIC 0U
#define OFF_SCHEMA 4U
#define OFF_FLAGS 6U
#define OFF_SEQ 8U
#define OFF_DEVICE 12U
#define OFF_SALT 32U
#define OFF_HASH 48U
#define OFF_SSID 80U
#define OFF_WIFI_CONFIGURED 113U
#define OFF_CHANNELS 114U
#define OFF_LED_TYPE 115U
#define OFF_LED_PIN 116U
#define OFF_LANG 117U
#define OFF_CRC 124U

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

static void copy_cstr(uint8_t *dst, size_t size, const char *src)
{
    size_t len = 0U;

    (void)memset(dst, 0, size);
    if (src == NULL) {
        return;
    }
    len = strlen(src);
    if (len >= size) {
        len = size - 1U;
    }
    (void)memcpy(dst, src, len);
}

static bool has_nul(const uint8_t *buf, size_t size)
{
    return memchr(buf, '\0', size) != NULL;
}

static uint32_t record_crc(const wolbox_config_record_t *record)
{
    return wolbox_crc32_ieee(record->bytes, OFF_CRC);
}

void wolbox_config_defaults(wolbox_settings_t *settings,
                            const char *device_id)
{
    if (settings == NULL) {
        return;
    }
    (void)memset(settings, 0, sizeof(*settings));
    copy_cstr((uint8_t *)settings->device_id, WOLBOX_DEVICE_ID_SIZE,
              device_id);
    settings->led_type = (uint8_t)WOLBOX_LED_PLAIN;
    settings->led_pin = 2U;
    settings->lang = 0U;
}

bool wolbox_config_record_encode(const wolbox_settings_t *settings,
                                 uint32_t seq,
                                 wolbox_config_record_t *record)
{
    if ((settings == NULL) || (record == NULL)) {
        return false;
    }
    (void)memset(record, 0, sizeof(*record));
    put_u32(record->bytes + OFF_MAGIC, WOLBOX_CONFIG_MAGIC);
    put_u16(record->bytes + OFF_SCHEMA, WOLBOX_CONFIG_SCHEMA);
    put_u16(record->bytes + OFF_FLAGS, 0U);
    put_u32(record->bytes + OFF_SEQ, seq);
    (void)memcpy(record->bytes + OFF_DEVICE, settings->device_id,
                 WOLBOX_DEVICE_ID_SIZE);
    (void)memcpy(record->bytes + OFF_SALT, settings->api_salt,
                 WOLBOX_API_SALT_SIZE);
    (void)memcpy(record->bytes + OFF_HASH, settings->api_hash,
                 WOLBOX_SHA256_SIZE);
    (void)memcpy(record->bytes + OFF_SSID, settings->wifi_ssid,
                 WOLBOX_CONFIG_SSID_SIZE);
    record->bytes[OFF_WIFI_CONFIGURED] = settings->wifi_configured;
    record->bytes[OFF_CHANNELS] = settings->channels_enabled;
    record->bytes[OFF_LED_TYPE] = settings->led_type;
    record->bytes[OFF_LED_PIN] = settings->led_pin;
    record->bytes[OFF_LANG] = settings->lang;
    put_u32(record->bytes + OFF_CRC, record_crc(record));
    return true;
}

bool wolbox_config_record_validate(const wolbox_config_record_t *record)
{
    if (record == NULL) {
        return false;
    }
    if (get_u32(record->bytes + OFF_MAGIC) != WOLBOX_CONFIG_MAGIC) {
        return false;
    }
    if (get_u16(record->bytes + OFF_SCHEMA) != WOLBOX_CONFIG_SCHEMA) {
        return false;
    }
    if (get_u32(record->bytes + OFF_CRC) != record_crc(record)) {
        return false;
    }
    if (!has_nul(record->bytes + OFF_DEVICE, WOLBOX_DEVICE_ID_SIZE)) {
        return false;
    }
    if (!has_nul(record->bytes + OFF_SSID, WOLBOX_CONFIG_SSID_SIZE)) {
        return false;
    }
    return true;
}

bool wolbox_config_record_decode(const wolbox_config_record_t *record,
                                 wolbox_settings_t *settings)
{
    if ((record == NULL) || (settings == NULL)) {
        return false;
    }
    if (!wolbox_config_record_validate(record)) {
        return false;
    }
    (void)memset(settings, 0, sizeof(*settings));
    (void)memcpy(settings->device_id, record->bytes + OFF_DEVICE,
                 WOLBOX_DEVICE_ID_SIZE);
    (void)memcpy(settings->api_salt, record->bytes + OFF_SALT,
                 WOLBOX_API_SALT_SIZE);
    (void)memcpy(settings->api_hash, record->bytes + OFF_HASH,
                 WOLBOX_SHA256_SIZE);
    (void)memcpy(settings->wifi_ssid, record->bytes + OFF_SSID,
                 WOLBOX_CONFIG_SSID_SIZE);
    settings->wifi_configured = record->bytes[OFF_WIFI_CONFIGURED];
    settings->channels_enabled = record->bytes[OFF_CHANNELS];
    settings->led_type = record->bytes[OFF_LED_TYPE];
    settings->led_pin = record->bytes[OFF_LED_PIN];
    settings->lang = record->bytes[OFF_LANG];
    return true;
}

uint32_t wolbox_config_record_seq(const wolbox_config_record_t *record)
{
    if (record == NULL) {
        return 0U;
    }
    return get_u32(record->bytes + OFF_SEQ);
}

bool wolbox_config_choose(const wolbox_config_record_t *a,
                          const wolbox_config_record_t *b,
                          wolbox_config_slot_t *slot,
                          wolbox_settings_t *settings)
{
    const wolbox_config_record_t *chosen = NULL;
    wolbox_config_slot_t chosen_slot = WOLBOX_CONFIG_SLOT_NONE;
    bool a_valid;
    bool b_valid;

    if ((slot == NULL) || (settings == NULL)) {
        return false;
    }
    a_valid = wolbox_config_record_validate(a);
    b_valid = wolbox_config_record_validate(b);

    if (a_valid && b_valid) {
        int32_t diff = (int32_t)(wolbox_config_record_seq(a) -
                                 wolbox_config_record_seq(b));
        if (diff >= 0) {
            chosen = a;
            chosen_slot = WOLBOX_CONFIG_SLOT_A;
        } else {
            chosen = b;
            chosen_slot = WOLBOX_CONFIG_SLOT_B;
        }
    } else if (a_valid) {
        chosen = a;
        chosen_slot = WOLBOX_CONFIG_SLOT_A;
    } else if (b_valid) {
        chosen = b;
        chosen_slot = WOLBOX_CONFIG_SLOT_B;
    }

    if (chosen == NULL) {
        return false;
    }
    if (!wolbox_config_record_decode(chosen, settings)) {
        return false;
    }
    *slot = chosen_slot;
    return true;
}
