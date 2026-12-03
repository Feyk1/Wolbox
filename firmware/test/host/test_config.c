#include <string.h>

#include "test_util.h"

#include "wolbox/config.h"

int main(void)
{
    wolbox_settings_t settings;
    wolbox_settings_t decoded;
    wolbox_config_record_t a;
    wolbox_config_record_t b;
    wolbox_config_slot_t slot;

    wolbox_config_defaults(&settings, "wolbox-885721c24868");
    CHECK(strcmp(settings.device_id, "wolbox-885721c24868") == 0);
    CHECK(settings.led_type == WOLBOX_LED_PLAIN);
    CHECK(settings.led_pin == 2U);
    CHECK(settings.wifi_configured == 0U);

    (void)strcpy(settings.wifi_ssid, "casa");
    settings.wifi_configured = 1U;
    settings.channels_enabled =
        WOLBOX_CHANNEL_TELEGRAM | WOLBOX_CHANNEL_WORKER;
    settings.api_salt[0] = 0x11U;
    settings.api_hash[0] = 0x22U;

    CHECK(wolbox_config_record_encode(&settings, 7U, &a));
    CHECK(wolbox_config_record_validate(&a));
    CHECK(wolbox_config_record_seq(&a) == 7U);
    CHECK(wolbox_config_record_decode(&a, &decoded));
    CHECK(strcmp(decoded.device_id, settings.device_id) == 0);
    CHECK(strcmp(decoded.wifi_ssid, "casa") == 0);
    CHECK(decoded.wifi_configured == 1U);
    CHECK(decoded.channels_enabled == settings.channels_enabled);
    CHECK(decoded.api_salt[0] == 0x11U);
    CHECK(decoded.api_hash[0] == 0x22U);

    a.bytes[20] ^= 0xFFU;
    CHECK(!wolbox_config_record_validate(&a));

    CHECK(wolbox_config_record_encode(&settings, 8U, &a));
    (void)strcpy(settings.wifi_ssid, "oficina");
    CHECK(wolbox_config_record_encode(&settings, 9U, &b));
    CHECK(wolbox_config_choose(&a, &b, &slot, &decoded));
    CHECK(slot == WOLBOX_CONFIG_SLOT_B);
    CHECK(strcmp(decoded.wifi_ssid, "oficina") == 0);

    CHECK(wolbox_config_record_encode(&settings, 0xFFFFFFFFU, &a));
    CHECK(wolbox_config_record_encode(&settings, 0U, &b));
    CHECK(wolbox_config_choose(&a, &b, &slot, &decoded));
    CHECK(slot == WOLBOX_CONFIG_SLOT_B);

    a.bytes[0] = 0U;
    b.bytes[0] = 0U;
    CHECK(!wolbox_config_choose(&a, &b, &slot, &decoded));
    CHECK(!wolbox_config_record_validate(NULL));
    CHECK(!wolbox_config_record_decode(NULL, &decoded));

    return 0;
}
