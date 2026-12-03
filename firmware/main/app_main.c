#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "wolbox/api_server.h"
#include "wolbox/config_service.h"
#include "wolbox/crypto_esp.h"
#include "wolbox/kv_nvs.h"
#include "wolbox/platform.h"
#include "wolbox/provisioning.h"
#include "wolbox/telegram_transport.h"
#include "wolbox/worker_transport.h"
#include "wolbox/wol.h"

#if CONFIG_WOLBOX_CONFIG_SELFTEST
#include <string.h>
#endif

#if CONFIG_WOLBOX_BOARD_PROBE
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define BOARD_PROBE_LED_GPIO 2
#define BOARD_PROBE_BLINKS 20

static void board_probe_task(void *arg)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << BOARD_PROBE_LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    (void)arg;
    ESP_ERROR_CHECK(gpio_config(&config));
    for (int i = 0; i < BOARD_PROBE_BLINKS; i++) {
        ESP_ERROR_CHECK(gpio_set_level(BOARD_PROBE_LED_GPIO, i % 2));
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    ESP_ERROR_CHECK(gpio_set_level(BOARD_PROBE_LED_GPIO, 0));
    vTaskDelete(NULL);
}
#endif

static const char *TAG = "wolbox";
static wolbox_config_service_t s_config;

static bool pairing_start_cb(void *ctx)
{
    return provisioning_start((wolbox_config_service_t *)ctx);
}

static bool pairing_active_cb(void *ctx)
{
    (void)ctx;
    return provisioning_is_active();
}

static void boot_clean_task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(30000));
    if (wolbox_config_service_boot_mark_clean(&s_config)) {
        ESP_LOGI(TAG, "boot clean: dirty counter cleared");
    } else {
        ESP_LOGW(TAG, "boot clean: could not clear dirty counter");
    }
    vTaskDelete(NULL);
}

#if CONFIG_WOLBOX_CONFIG_SELFTEST
static void config_selftest(wolbox_config_service_t *service)
{
    uint8_t key[WOLBOX_API_KEY_SIZE];
    uint8_t out[64];
    size_t out_len = 0U;
    const char text[] = "wolbox-selftest";
    bool ok = true;

    wolbox_random_bytes(key, sizeof(key));
    ok = ok && wolbox_config_service_set_api_key(service, key);
    ok = ok && wolbox_config_service_verify_api_key(service, key);
    key[0] ^= 0x01U;
    ok = ok && !wolbox_config_service_verify_api_key(service, key);
    key[0] ^= 0x01U;
    ok = ok && wolbox_config_service_seal(
                   service, "selftest", (const uint8_t *)text,
                   sizeof(text) - 1U);
    ok = ok && wolbox_config_service_open(service, "selftest", out, &out_len);
    ok = ok && (out_len == (sizeof(text) - 1U));
    ok = ok && (memcmp(out, text, sizeof(text) - 1U) == 0);
    ok = ok && wolbox_config_service_clear_api_key(service);
    ESP_LOGI(TAG, "config selftest: %s (api key cleared)",
             ok ? "PASS" : "FAIL");
}
#endif

void app_main(void)
{
    esp_err_t err = nvs_flash_init();

    if ((err == ESP_ERR_NVS_NO_FREE_PAGES) ||
        (err == ESP_ERR_NVS_NEW_VERSION_FOUND)) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    esp_chip_info_t chip;
    uint32_t flash_size = 0U;

    esp_chip_info(&chip);
    ESP_ERROR_CHECK(esp_flash_get_size(esp_flash_default_chip, &flash_size));

    ESP_LOGI(TAG, "Wolbox boot: chip=%d rev=%d cores=%d flash=%lu bytes",
             (int)chip.model, (int)chip.revision, (int)chip.cores,
             (unsigned long)flash_size);
    ESP_LOGI(TAG, "magic packet=%u bytes uptime=%llu ms",
             (unsigned)WOLBOX_WOL_PACKET_SIZE,
             (unsigned long long)wolbox_time_ms());

    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA));
    if (wolbox_config_service_init(&s_config, wolbox_kv_nvs(),
                                   wolbox_crypto_esp(), mac)) {
        ESP_LOGI(TAG, "device_id=%s seq=%lu led=%u/%u wifi=%u",
                 s_config.settings.device_id, (unsigned long)s_config.seq,
                 (unsigned)s_config.settings.led_type,
                 (unsigned)s_config.settings.led_pin,
                 (unsigned)s_config.settings.wifi_configured);
#if CONFIG_WOLBOX_CONFIG_SELFTEST
        config_selftest(&s_config);
#endif
        wolbox_api_server_set_pairing(pairing_start_cb, pairing_active_cb,
                                      &s_config);
        bool force_ap = false;

        if (!wolbox_config_service_boot_begin(&s_config, &force_ap)) {
            ESP_LOGW(TAG, "boot state unavailable");
        }
        (void)xTaskCreate(boot_clean_task, "boot_clean", 3072, NULL, 4, NULL);

        if (force_ap) {
            ESP_LOGW(TAG, "recovery: three dirty boots; starting AP");
            if (!provisioning_start(&s_config)) {
                ESP_LOGE(TAG, "recovery AP failed");
            }
        } else if (!provisioning_boot(&s_config)) {
            ESP_LOGE(TAG, "provisioning failed");
        }
        if ((!force_ap) && (!provisioning_is_active())) {
            if (!wolbox_api_server_start(&s_config)) {
                ESP_LOGE(TAG, "API server failed");
            }
            if (!telegram_start(&s_config)) {
                ESP_LOGE(TAG, "Telegram task failed");
            }
            if (!worker_start(&s_config)) {
                ESP_LOGE(TAG, "Worker task failed");
            }
        }
    } else {
        ESP_LOGE(TAG, "config service init failed");
    }

#if CONFIG_WOLBOX_BOARD_PROBE
    (void)xTaskCreate(board_probe_task, "board_probe", 2048, NULL, 5, NULL);
    ESP_LOGI(TAG, "board probe: blinking GPIO2 for 10 s");
#endif
}
