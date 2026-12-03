idf_component_register(
    SRCS "src/wifi_mgr.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_wifi esp_netif esp_event nvs_flash lwip mdns
)
