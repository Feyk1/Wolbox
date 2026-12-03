idf_component_register(
    SRCS "src/telegram_transport.c"
    INCLUDE_DIRS "include"
    REQUIRES config_service core platform scan time_sync wifi_mgr wol_service
             json esp_http_client esp-tls esp_app_format esp_system
)
