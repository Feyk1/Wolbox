#include "wolbox/wifi_mgr.h"

#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "mdns.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1

static const char *TAG = "wifi_mgr";
static EventGroupHandle_t s_events;
static esp_netif_t *s_ap_netif;
static esp_netif_t *s_sta_netif;
static wifi_mgr_state_t s_state = WIFI_MGR_AP;
static bool s_initialized;
static bool s_started;
static bool s_ap_started;
static bool s_mdns_started;
static char s_ip[16];
static int s_last_reason = -1;

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id,
                               void *data)
{
    (void)arg;
    (void)data;

    if ((base == WIFI_EVENT) && (id == WIFI_EVENT_AP_START)) {
        ESP_LOGI(TAG, "AP started");
    } else if ((base == WIFI_EVENT) && (id == WIFI_EVENT_STA_CONNECTED)) {
        ESP_LOGI(TAG, "STA connected, waiting for IP");
    } else if ((base == WIFI_EVENT) && (id == WIFI_EVENT_STA_DISCONNECTED)) {
        const wifi_event_sta_disconnected_t *event =
            (const wifi_event_sta_disconnected_t *)data;
        s_last_reason = (event != NULL) ? (int)event->reason : -1;
        s_state = WIFI_MGR_ERROR;
        if (s_events != NULL) {
            (void)xEventGroupSetBits(s_events, WIFI_FAIL_BIT);
        }
        ESP_LOGW(TAG, "STA disconnected, reason=%d", s_last_reason);
    }
}

static void start_mdns(void)
{
    esp_err_t err;

    if (s_mdns_started) {
        return;
    }
    err = mdns_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "mDNS init failed: %s", esp_err_to_name(err));
        return;
    }
    (void)mdns_hostname_set("wolbox");
    (void)mdns_instance_name_set("Wolbox");
    (void)mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0);
    s_mdns_started = true;
    ESP_LOGI(TAG, "mDNS: http://wolbox.local/");
}

static void ip_event_handler(void *arg, esp_event_base_t base, int32_t id,
                             void *data)
{
    (void)arg;
    (void)base;

    if ((id == IP_EVENT_STA_GOT_IP) && (data != NULL)) {
        const ip_event_got_ip_t *event = (const ip_event_got_ip_t *)data;
        (void)snprintf(s_ip, sizeof(s_ip), IPSTR, IP2STR(&event->ip_info.ip));
        s_state = WIFI_MGR_STA_CONNECTED;
        if (s_events != NULL) {
            (void)xEventGroupSetBits(s_events, WIFI_CONNECTED_BIT);
        }
        ESP_LOGI(TAG, "got IP %s", s_ip);
        start_mdns();
    }
}

bool wifi_mgr_init(void)
{
    if (s_initialized) {
        return true;
    }

    esp_err_t err = esp_netif_init();
    if ((err != ESP_OK) && (err != ESP_ERR_INVALID_STATE)) {
        return false;
    }
    err = esp_event_loop_create_default();
    if ((err != ESP_OK) && (err != ESP_ERR_INVALID_STATE)) {
        return false;
    }

    s_ap_netif = esp_netif_create_default_wifi_ap();
    s_sta_netif = esp_netif_create_default_wifi_sta();
    if ((s_ap_netif == NULL) || (s_sta_netif == NULL)) {
        return false;
    }

    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&config) != ESP_OK) {
        return false;
    }
    if (esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                   &wifi_event_handler, NULL) != ESP_OK) {
        return false;
    }
    if (esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                   &ip_event_handler, NULL) != ESP_OK) {
        return false;
    }
    if (esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK) {
        return false;
    }

    s_events = xEventGroupCreate();
    if (s_events == NULL) {
        return false;
    }
    s_initialized = true;
    return true;
}

bool wifi_mgr_start_ap(const char *ssid)
{
    wifi_config_t ap = {0};
    size_t len;

    if ((ssid == NULL) || (!s_initialized)) {
        return false;
    }
    len = strlen(ssid);
    if ((len == 0U) || (len > sizeof(ap.ap.ssid))) {
        return false;
    }
    (void)memcpy(ap.ap.ssid, ssid, len);
    ap.ap.ssid_len = (uint8_t)len;
    ap.ap.channel = 1U;
    ap.ap.max_connection = 4U;
    ap.ap.authmode = WIFI_AUTH_OPEN;
    ap.ap.pmf_cfg.required = false;

    if (!s_started) {
        if (esp_wifi_set_mode(WIFI_MODE_APSTA) != ESP_OK) {
            return false;
        }
        if (esp_wifi_set_config(WIFI_IF_AP, &ap) != ESP_OK) {
            return false;
        }
        if (esp_wifi_start() != ESP_OK) {
            return false;
        }
        s_started = true;
    } else {
        if (esp_wifi_set_mode(WIFI_MODE_APSTA) != ESP_OK) {
            return false;
        }
        if (esp_wifi_set_config(WIFI_IF_AP, &ap) != ESP_OK) {
            return false;
        }
    }

    s_ap_started = true;
    s_state = WIFI_MGR_AP;
    ESP_LOGI(TAG, "AP %s", ssid);
    return true;
}

bool wifi_mgr_stop_ap(void)
{
    if ((!s_initialized) || (!s_ap_started)) {
        return true;
    }
    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK) {
        return false;
    }
    s_ap_started = false;
    if (s_state != WIFI_MGR_STA_CONNECTED) {
        s_state = WIFI_MGR_ERROR;
    }
    ESP_LOGI(TAG, "AP stopped");
    return true;
}

bool wifi_mgr_connect_sta(const char *ssid, const char *password,
                          uint32_t timeout_ms)
{
    wifi_config_t sta = {0};
    size_t ssid_len;
    size_t pass_len;
    EventBits_t bits;

    if ((ssid == NULL) || (password == NULL) || (!s_initialized)) {
        return false;
    }
    ssid_len = strlen(ssid);
    pass_len = strlen(password);
    if ((ssid_len == 0U) || (ssid_len > sizeof(sta.sta.ssid)) ||
        (pass_len > sizeof(sta.sta.password))) {
        return false;
    }
    (void)memcpy(sta.sta.ssid, ssid, ssid_len);
    (void)memcpy(sta.sta.password, password, pass_len);
    sta.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    sta.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    sta.sta.pmf_cfg.capable = true;
    sta.sta.pmf_cfg.required = false;

    (void)xEventGroupClearBits(s_events, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);
    s_last_reason = -1;
    s_state = WIFI_MGR_STA_CONNECTING;

    if (!s_started) {
        if (esp_wifi_set_mode(s_ap_started ? WIFI_MODE_APSTA : WIFI_MODE_STA) !=
            ESP_OK) {
            return false;
        }
        if (esp_wifi_start() != ESP_OK) {
            return false;
        }
        s_started = true;
    } else if (esp_wifi_set_mode(s_ap_started ? WIFI_MODE_APSTA
                                             : WIFI_MODE_STA) != ESP_OK) {
        return false;
    }
    if (esp_wifi_set_config(WIFI_IF_STA, &sta) != ESP_OK) {
        return false;
    }
    if (esp_wifi_connect() != ESP_OK) {
        return false;
    }

    bits = xEventGroupWaitBits(s_events, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                               pdFALSE, pdFALSE, pdMS_TO_TICKS(timeout_ms));
    if ((bits & WIFI_CONNECTED_BIT) != 0U) {
        s_state = WIFI_MGR_STA_CONNECTED;
        return true;
    }
    s_state = WIFI_MGR_ERROR;
    return false;
}

bool wifi_mgr_get_ip(char *out, size_t len)
{
    esp_netif_ip_info_t info;

    if ((out == NULL) || (len == 0U)) {
        return false;
    }
    if (s_ip[0] != '\0') {
        if (strlen(s_ip) >= len) {
            return false;
        }
        (void)strcpy(out, s_ip);
        return true;
    }
    if ((s_sta_netif == NULL) ||
        (esp_netif_get_ip_info(s_sta_netif, &info) != ESP_OK) ||
        (info.ip.addr == 0U)) {
        out[0] = '\0';
        return false;
    }
    return esp_ip4addr_ntoa(&info.ip, out, (int)len) != NULL;
}

wifi_mgr_state_t wifi_mgr_state(void)
{
    return s_state;
}

const char *wifi_mgr_state_name(void)
{
    switch (s_state) {
    case WIFI_MGR_AP: return "ap";
    case WIFI_MGR_STA_CONNECTING: return "connecting";
    case WIFI_MGR_STA_CONNECTED: return "connected";
    default: return "error";
    }
}

int wifi_mgr_scan(wifi_mgr_ap_t *out, size_t max)
{
    wifi_scan_config_t config = {0};
    wifi_ap_record_t records[WIFI_MGR_SCAN_MAX];
    uint16_t found;
    int count;
    int i;

    if ((out == NULL) || (max == 0U) || (!s_initialized)) {
        return -1;
    }
    config.show_hidden = true;
    if (esp_wifi_scan_start(&config, true) != ESP_OK) {
        return -1;
    }
    found = WIFI_MGR_SCAN_MAX;
    if (esp_wifi_scan_get_ap_records(&found, records) != ESP_OK) {
        (void)esp_wifi_clear_ap_list();
        return -1;
    }
    count = (int)found;
    if ((size_t)count > max) {
        count = (int)max;
    }
    for (i = 0; i < count; i++) {
        (void)memset(&out[i], 0, sizeof(out[i]));
        (void)memcpy(out[i].ssid, records[i].ssid, sizeof(out[i].ssid) - 1U);
        out[i].rssi = records[i].rssi;
        out[i].auth = (uint8_t)records[i].authmode;
    }
    (void)esp_wifi_clear_ap_list();
    return count;
}

int wifi_mgr_last_reason(void)
{
    return s_last_reason;
}

int wifi_mgr_get_rssi(void)
{
    wifi_ap_record_t ap;

    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        return ap.rssi;
    }
    return 0;
}
