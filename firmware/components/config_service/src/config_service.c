#include "wolbox/config_service.h"

#include <string.h>

#include "wolbox/auth.h"
#include "wolbox/boot.h"
#include "wolbox/platform.h"
#include "wolbox/secret.h"

#define KV_CFG_A "cfg_a"
#define KV_CFG_B "cfg_b"
#define KV_DEVKEY "devkey"
#define KV_BOOT_DIRTY "boot_dirty"
#define KV_BOOT_COUNT "boot_count"
#define KV_DEVICES "devices"

static const char *slot_key(uint8_t slot)
{
    return (slot == WOLBOX_CONFIG_SLOT_B) ? KV_CFG_B : KV_CFG_A;
}

static bool load_record(const wolbox_kv_t *kv, const char *key,
                        wolbox_config_record_t *out)
{
    size_t len = sizeof(*out);

    if ((kv == NULL) || (key == NULL) || (out == NULL)) {
        return false;
    }
    return kv->get(kv->ctx, key, out, &len) && (len == sizeof(*out));
}

static bool load_device_key(wolbox_config_service_t *service)
{
    size_t len = sizeof(service->device_key);

    if (service->kv->get(service->kv->ctx, KV_DEVKEY, service->device_key,
                         &len) &&
        (len == sizeof(service->device_key))) {
        return true;
    }

    wolbox_random_bytes(service->device_key, sizeof(service->device_key));
    if (!service->kv->set(service->kv->ctx, KV_DEVKEY, service->device_key,
                          sizeof(service->device_key))) {
        return false;
    }
    return service->kv->commit(service->kv->ctx);
}

bool wolbox_config_service_init(wolbox_config_service_t *service,
                                const wolbox_kv_t *kv,
                                const wolbox_crypto_t *crypto,
                                const uint8_t mac[6])
{
    wolbox_config_record_t a;
    wolbox_config_record_t b;
    wolbox_config_slot_t slot = WOLBOX_CONFIG_SLOT_NONE;
    bool a_loaded;
    bool b_loaded;
    char device_id[WOLBOX_DEVICE_ID_SIZE];

    if ((service == NULL) || (kv == NULL) || (crypto == NULL) || (mac == NULL)) {
        return false;
    }
    (void)memset(service, 0, sizeof(*service));
    service->kv = kv;
    service->crypto = crypto;
    service->active_slot = WOLBOX_CONFIG_SLOT_NONE;

    if (!load_device_key(service)) {
        return false;
    }

    a_loaded = load_record(kv, KV_CFG_A, &a);
    b_loaded = load_record(kv, KV_CFG_B, &b);
    if (wolbox_config_choose(a_loaded ? &a : NULL, b_loaded ? &b : NULL,
                             &slot, &service->settings)) {
        service->active_slot = (uint8_t)slot;
        service->seq = wolbox_config_record_seq(
            (slot == WOLBOX_CONFIG_SLOT_A) ? &a : &b);
        service->ready = true;
        return true;
    }

    if (!wolbox_device_id_from_mac(mac, device_id)) {
        return false;
    }
    wolbox_config_defaults(&service->settings, device_id);
    service->seq = 0U;
    service->active_slot = WOLBOX_CONFIG_SLOT_NONE;
    service->ready = true;
    return wolbox_config_service_save(service);
}

bool wolbox_config_service_save(wolbox_config_service_t *service)
{
    wolbox_config_record_t record;
    uint8_t next_slot;
    uint32_t next_seq;

    if ((service == NULL) || (!service->ready)) {
        return false;
    }

    if (service->active_slot == WOLBOX_CONFIG_SLOT_A) {
        next_slot = WOLBOX_CONFIG_SLOT_B;
    } else {
        next_slot = WOLBOX_CONFIG_SLOT_A;
    }
    next_seq = service->seq + 1U;

    if (!wolbox_config_record_encode(&service->settings, next_seq, &record)) {
        return false;
    }
    if (!service->kv->set(service->kv->ctx, slot_key(next_slot), record.bytes,
                          sizeof(record.bytes))) {
        return false;
    }
    if (!service->kv->commit(service->kv->ctx)) {
        return false;
    }

    service->seq = next_seq;
    service->active_slot = next_slot;
    return true;
}

bool wolbox_config_service_set_api_key(wolbox_config_service_t *service,
                                       const uint8_t key[32])
{
    wolbox_api_key_record_t record;

    if ((service == NULL) || (key == NULL)) {
        return false;
    }
    wolbox_random_bytes(record.salt, sizeof(record.salt));
    if (!wolbox_api_key_record_make(service->crypto, key, record.salt,
                                    &record)) {
        return false;
    }
    (void)memcpy(service->settings.api_salt, record.salt,
                 sizeof(service->settings.api_salt));
    (void)memcpy(service->settings.api_hash, record.hash,
                 sizeof(service->settings.api_hash));
    return wolbox_config_service_save(service);
}

bool wolbox_config_service_verify_api_key(
    const wolbox_config_service_t *service, const uint8_t key[32])
{
    wolbox_api_key_record_t record;

    if ((service == NULL) || (key == NULL)) {
        return false;
    }
    (void)memcpy(record.salt, service->settings.api_salt, sizeof(record.salt));
    (void)memcpy(record.hash, service->settings.api_hash, sizeof(record.hash));
    return wolbox_api_key_record_verify(service->crypto, key, &record);
}

bool wolbox_config_service_clear_api_key(wolbox_config_service_t *service)
{
    if (service == NULL) {
        return false;
    }
    (void)memset(service->settings.api_salt, 0,
                 sizeof(service->settings.api_salt));
    (void)memset(service->settings.api_hash, 0,
                 sizeof(service->settings.api_hash));
    return wolbox_config_service_save(service);
}

bool wolbox_config_service_seal(wolbox_config_service_t *service,
                                const char *key, const uint8_t *plain,
                                size_t len)
{
    wolbox_secret_blob_t blob;

    if ((service == NULL) || (key == NULL)) {
        return false;
    }
    if (!wolbox_secret_seal(service->crypto, service->device_key, plain, len,
                            &blob)) {
        return false;
    }
    if (!service->kv->set(service->kv->ctx, key, blob.bytes, blob.len)) {
        return false;
    }
    return service->kv->commit(service->kv->ctx);
}

bool wolbox_config_service_open(wolbox_config_service_t *service,
                                const char *key, uint8_t *plain, size_t *len)
{
    wolbox_secret_blob_t blob;
    size_t stored = sizeof(blob.bytes);

    if ((service == NULL) || (key == NULL) || (len == NULL)) {
        return false;
    }
    if (!service->kv->get(service->kv->ctx, key, blob.bytes, &stored)) {
        return false;
    }
    blob.len = stored;
    return wolbox_secret_open(service->crypto, service->device_key, &blob,
                              plain, len);
}

static bool kv_get_u8(const wolbox_kv_t *kv, const char *key, uint8_t *out)
{
    uint8_t value = 0U;
    size_t len = sizeof(value);

    if ((kv == NULL) || (key == NULL) || (out == NULL)) {
        return false;
    }
    if (!kv->get(kv->ctx, key, &value, &len) || (len != sizeof(value))) {
        return false;
    }
    *out = value;
    return true;
}

static bool kv_set_u8(const wolbox_kv_t *kv, const char *key, uint8_t value)
{
    if ((kv == NULL) || (key == NULL)) {
        return false;
    }
    return kv->set(kv->ctx, key, &value, sizeof(value));
}

bool wolbox_config_service_boot_begin(wolbox_config_service_t *service,
                                      bool *force_ap)
{
    uint8_t dirty = 0U;
    uint8_t count = 0U;
    wolbox_boot_state_t state;

    if ((service == NULL) || (force_ap == NULL)) {
        return false;
    }
    (void)kv_get_u8(service->kv, KV_BOOT_DIRTY, &dirty);
    (void)kv_get_u8(service->kv, KV_BOOT_COUNT, &count);
    state.count = count;
    state.dirty = dirty != 0U;
    state.force_ap = false;
    wolbox_boot_state_on_boot(&state, dirty != 0U);

    if (!kv_set_u8(service->kv, KV_BOOT_DIRTY, 1U) ||
        !kv_set_u8(service->kv, KV_BOOT_COUNT, state.count) ||
        !service->kv->commit(service->kv->ctx)) {
        return false;
    }
    *force_ap = state.force_ap;
    return true;
}

bool wolbox_config_service_boot_mark_clean(wolbox_config_service_t *service)
{
    if (service == NULL) {
        return false;
    }
    if (!kv_set_u8(service->kv, KV_BOOT_DIRTY, 0U) ||
        !kv_set_u8(service->kv, KV_BOOT_COUNT, 0U)) {
        return false;
    }
    return service->kv->commit(service->kv->ctx);
}

bool wolbox_config_service_clean_reboot(wolbox_config_service_t *service)
{
    if (!wolbox_config_service_boot_mark_clean(service)) {
        return false;
    }
    wolbox_reset_clean();
    return true;
}

bool wolbox_config_service_set_led(wolbox_config_service_t *service,
                                   uint8_t type, uint8_t pin)
{
    uint8_t previous_type;
    uint8_t previous_pin;

    if ((service == NULL) || (type > (uint8_t)WOLBOX_LED_WS2812) ||
        (pin > 39U)) {
        return false;
    }
    previous_type = service->settings.led_type;
    previous_pin = service->settings.led_pin;
    service->settings.led_type = type;
    service->settings.led_pin = pin;
    if (!wolbox_config_service_save(service)) {
        service->settings.led_type = previous_type;
        service->settings.led_pin = previous_pin;
        return false;
    }
    return true;
}

bool wolbox_config_service_set_channel(wolbox_config_service_t *service,
                                       uint8_t channel, bool enabled)
{
    uint8_t previous;

    if ((service == NULL) ||
        ((channel != WOLBOX_CHANNEL_TELEGRAM) &&
         (channel != WOLBOX_CHANNEL_WORKER) &&
         (channel != WOLBOX_CHANNEL_TAILSCALE))) {
        return false;
    }
    previous = service->settings.channels_enabled;
    if (enabled) {
        service->settings.channels_enabled |= channel;
    } else {
        service->settings.channels_enabled &= (uint8_t)~channel;
    }
    if (!wolbox_config_service_save(service)) {
        service->settings.channels_enabled = previous;
        return false;
    }
    return true;
}

bool wolbox_config_service_devices_load(wolbox_config_service_t *service,
                                        wolbox_device_list_t *list)
{
    uint8_t blob[WOLBOX_DEVICE_LIST_SIZE];
    size_t len = sizeof(blob);

    if ((service == NULL) || (list == NULL)) {
        return false;
    }
    wolbox_device_list_init(list);
    if (!service->kv->get(service->kv->ctx, KV_DEVICES, blob, &len)) {
        return true;
    }
    return wolbox_device_list_decode(blob, len, list);
}

bool wolbox_config_service_devices_save(wolbox_config_service_t *service,
                                        const wolbox_device_list_t *list)
{
    uint8_t blob[WOLBOX_DEVICE_LIST_SIZE];
    size_t len = sizeof(blob);

    if ((service == NULL) || (list == NULL)) {
        return false;
    }
    if (!wolbox_device_list_encode(list, blob, &len)) {
        return false;
    }
    if (!service->kv->set(service->kv->ctx, KV_DEVICES, blob, len)) {
        return false;
    }
    return service->kv->commit(service->kv->ctx);
}
