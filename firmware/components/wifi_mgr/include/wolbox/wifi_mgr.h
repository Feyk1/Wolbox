#ifndef WOLBOX_WIFI_MGR_H
#define WOLBOX_WIFI_MGR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define WIFI_MGR_SCAN_MAX 20U

typedef enum {
    WIFI_MGR_AP = 0,
    WIFI_MGR_STA_CONNECTING,
    WIFI_MGR_STA_CONNECTED,
    WIFI_MGR_ERROR
} wifi_mgr_state_t;

typedef struct {
    char ssid[33];
    int8_t rssi;
    uint8_t auth;
} wifi_mgr_ap_t;

bool wifi_mgr_init(void);
bool wifi_mgr_start_ap(const char *ssid);
bool wifi_mgr_stop_ap(void);
bool wifi_mgr_connect_sta(const char *ssid, const char *password,
                          uint32_t timeout_ms);
bool wifi_mgr_get_ip(char *out, size_t len);
wifi_mgr_state_t wifi_mgr_state(void);
const char *wifi_mgr_state_name(void);

/** @brief Scans 2.4 GHz networks; returns the count or -1 on error. */
int wifi_mgr_scan(wifi_mgr_ap_t *out, size_t max);

/** @brief Last STA disconnect reason (ESP-IDF code), or -1. */
int wifi_mgr_last_reason(void);

/** @brief Current STA RSSI in dBm, or 0 when not connected. */
int wifi_mgr_get_rssi(void);

#endif /* WOLBOX_WIFI_MGR_H */
