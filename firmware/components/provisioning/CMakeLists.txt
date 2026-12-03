idf_component_register(
    SRCS "src/provisioning.c"
    INCLUDE_DIRS "include"
    REQUIRES wifi_mgr config_service core platform api_server
             transport_telegram transport_worker json
             esp_http_server esp_timer esp_wifi esp_netif nvs_flash
             esp_hw_support lwip
)
