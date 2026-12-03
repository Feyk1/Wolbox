idf_component_register(
    SRCS "src/worker_transport.c"
    INCLUDE_DIRS "include"
    REQUIRES config_service core platform wifi_mgr wol_service
             transport_telegram json esp_websocket_client esp_app_format
             esp_system
)
