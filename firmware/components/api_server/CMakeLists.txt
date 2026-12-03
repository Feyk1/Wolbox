idf_component_register(
    SRCS "src/api_server.c"
    INCLUDE_DIRS "include"
    REQUIRES config_service core platform wifi_mgr scan wol_service
             transport_telegram transport_worker json esp_http_server
             joltwallet__littlefs esp_hw_support esp_system esp_app_format
             spi_flash
)
