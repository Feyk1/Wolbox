#include "wolbox/time_sync.h"

#include <time.h>

#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "freertos/FreeRTOS.h"

#define TIME_MIN_VALID 1600000000L

static const char *TAG = "time_sync";
static bool s_started;

void time_sync_start(void)
{
    esp_sntp_config_t config;

    if (s_started) {
        return;
    }
    config = (esp_sntp_config_t)ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    if (esp_netif_sntp_init(&config) == ESP_OK) {
        s_started = true;
        ESP_LOGI(TAG, "SNTP started");
    } else {
        ESP_LOGW(TAG, "SNTP init failed");
    }
}

bool time_sync_wait(uint32_t timeout_ms)
{
    if (time_sync_ready()) {
        return true;
    }
    time_sync_start();
    if (!s_started) {
        return false;
    }
    return esp_netif_sntp_sync_wait(pdMS_TO_TICKS(timeout_ms)) == ESP_OK;
}

bool time_sync_ready(void)
{
    time_t now = time(NULL);

    return now > (time_t)TIME_MIN_VALID;
}
